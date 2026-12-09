<host:doc xmlns:host="http://www.hickorydocs.com/1.0">
# Mount the Rust text engine in SwiftUI

For maintainers embedding the Rust editor in SwiftUI. The macOS host shapes
visible rows with Core Text. On iOS, a UIKit text view edits a bounded source
window. Both get their source, offsets and revision checks from the same
Rust buffer.

## Pass ownership across the native boundary

The buffer has one owner. An immutable opening snapshot can be prepared on a worker, then used to
mount an independent editor on the UI thread. A snapshot retains the shared rope and can outlive
the buffer. This lets a host capture a snapshot for layout or analysis and
drop it whenever the consumer finishes. The host supplies slices with explicit
lengths so embedded NUL bytes remain readable.

When a host already retains the previous published snapshot, the replacement or proven adjacent-restore
receipt can identify the changed byte ranges without joining either document.
Expose it through the same ownership boundary: borrow both snapshots, validate
the exact predecessor, and write both output ranges only after success. Null,
aliased outputs and missing receipts leave output memory unchanged. These are
UTF-8 source ranges even though the editing ABI accepts UTF-16 selections. Use
the rope-indexed byte-to-UTF-16 query for receipt endpoints; it refuses UTF-8
interiors instead of scanning a prefix or rounding inside a scalar. A
host must still map normalization boundaries and schedule reconciliation for a
receipt miss; this API does not make a full-text accessibility bridge bounded.

<host:copy id="editor-c-ownership">
use crate::{Buffer, EditError, Snapshot, SourceProjection};
use std::{ffi::c_void, ops::Range, ptr, slice, str};

const OK: i32 = 0;
const INVALID: i32 = 1;
const STALE: i32 = 2;

#[repr(C)]
pub struct HickEditorRange {
    pub(crate) start: usize,
    pub(crate) end: usize,
}

// Non-null pointers come from the matching constructors and remain live for
// the entire call. The public header specifies buffer and snapshot ownership.
pub(crate) unsafe fn utf8<'a>(bytes: *const u8, len: usize) -> Option<&'a str> {
    if len == 0 {
        return Some("");
    }
    if bytes.is_null() || len > isize::MAX as usize {
        return None;
    }
    // SAFETY: the caller provides a readable input of exactly len bytes.
    str::from_utf8(unsafe { slice::from_raw_parts(bytes, len) }).ok()
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_open(bytes: *const u8, len: usize) -> *mut Buffer {
    // SAFETY: the input belongs to the caller and lives through this call.
    match unsafe { utf8(bytes, len) } {
        Some(text) => Box::into_raw(Box::new(Buffer::new(text))),
        None => ptr::null_mut(),
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_close(buffer: *mut Buffer) {
    if !buffer.is_null() {
        // SAFETY: only the owner closes the pointer allocated by hick_editor_open.
        drop(unsafe { Box::from_raw(buffer) });
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_snapshot(buffer: *const Buffer) -> *mut Snapshot {
    // SAFETY: the caller keeps the document handle live and excludes writers.
    let Some(buffer) = (unsafe { buffer.as_ref() }) else {
        return ptr::null_mut();
    };
    Box::into_raw(Box::new(buffer.snapshot()))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_release(snapshot: *mut Snapshot) {
    if !snapshot.is_null() {
        // SAFETY: only the owner releases the pointer allocated by hick_editor_snapshot.
        drop(unsafe { Box::from_raw(snapshot) });
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_snapshot_matches(a: *const Snapshot, b: *const Snapshot) -> bool {
    // SAFETY: each non-null pointer belongs to an independently retained snapshot.
    let (Some(a), Some(b)) = (unsafe { a.as_ref() }, unsafe { b.as_ref() }) else { return false };
    a.same_revision(b)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_snapshot_change(
    after: *const Snapshot,
    before: *const Snapshot,
    removed: *mut HickEditorRange,
    inserted: *mut HickEditorRange,
) -> i32 {
    // SAFETY: live source handles are borrowed; distinct output ranges are
    // exclusively writable for this call. Do not touch either output on miss.
    if removed.is_null() || inserted.is_null() || removed == inserted {
        return INVALID;
    }
    let (Some(after), Some(before)) = (unsafe { after.as_ref() }, unsafe { before.as_ref() })
    else { return INVALID };
    let Some(change) = after.change_from(before) else { return INVALID };
    unsafe {
        removed.write(HickEditorRange { start: change.before.start, end: change.before.end });
        inserted.write(HickEditorRange { start: change.after.start, end: change.after.end });
    }
    OK
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_snapshot_equal(a: *const Snapshot, b: *const Snapshot) -> bool {
    // SAFETY: the caller retains both immutable handles for this comparison.
    let (Some(a), Some(b)) = (unsafe { a.as_ref() }, unsafe { b.as_ref() }) else { return false };
    a.same_text(b)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_snapshot_equal_bytes(
    snapshot: *const Snapshot,
    bytes: *const u8,
    len: usize,
) -> bool {
    // SAFETY: the snapshot is held for this call and the input is borrowed.
    let Some(snapshot) = (unsafe { snapshot.as_ref() }) else { return false };
    if len == 0 {
        return snapshot.len_bytes() == 0;
    }
    if bytes.is_null() || len > isize::MAX as usize {
        return false;
    }
    snapshot.matches_bytes(unsafe { slice::from_raw_parts(bytes, len) })
}

</host:copy>

Convert Apple UTF-16 ranges to byte ranges using that same snapshot. The
caller provides output space only for the requested bytes. A capacity or
boundary failure returns before copying into that space.
Literal search exposes only its match ranges. Keep the visitor synchronous
so the caller can stop at a cancellation or result limit and release its
context as soon as the call returns.

Expose checked authored-scalar/UTF-16 conversions on the retained snapshot so
native accessibility adapters can translate document coordinates independently
of mounted slices. Validate both the handle and writable output before mapping;
invalid offsets never overwrite the caller's previous value. This ABI does not
normalize CRLF or implement GTK's accessible projection, geometry or events.

An optional projection handle collapses CRLF coordinates while retaining its
source snapshot. Hosts explicitly construct it on a worker, then check revision
identity before attaching it. Closing the buffer or the caller's snapshot does
not invalidate the index. A source offset between CR and LF is refused rather
than rounded into an unrelated accessible action. This layer maps positions;
source-text retrieval and native accessibility events still belong to the host.
`hick_editor_projection_try_open` queries only a live verified cache and never
scans source or waits for its lock. A miss queues normal worker construction.
Retain the previous projection while editing and trying the new revision;
snapshots keep weak cache references so Undo does not pin every full index.
The returned handle is independently owned, and exact-revision checks still
apply even when two handles share the same coordinate vector.

<host:copy id="editor-c-ranges">
#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_utf16_length(snapshot: *const Snapshot) -> usize {
    // SAFETY: the caller keeps the immutable snapshot handle live.
    unsafe { snapshot.as_ref() }.map_or(0, Snapshot::len_utf16)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_scalar_length(snapshot: *const Snapshot) -> usize {
    // SAFETY: the caller keeps the immutable snapshot handle live.
    unsafe { snapshot.as_ref() }.map_or(0, Snapshot::len_scalars)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_scalar_to_utf16(
    snapshot: *const Snapshot,
    offset: usize,
    out: *mut usize,
) -> i32 {
    // SAFETY: the snapshot is live and out is null or exclusively writable.
    let (Some(snapshot), Some(out)) = (unsafe { snapshot.as_ref() }, unsafe { out.as_mut() })
    else {
        return INVALID;
    };
    let Some(mapped) = snapshot.scalar_to_utf16(offset) else { return INVALID };
    *out = mapped;
    OK
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_utf16_to_scalar(
    snapshot: *const Snapshot,
    offset: usize,
    out: *mut usize,
) -> i32 {
    // SAFETY: the snapshot is live and out is null or exclusively writable.
    let (Some(snapshot), Some(out)) = (unsafe { snapshot.as_ref() }, unsafe { out.as_mut() })
    else {
        return INVALID;
    };
    let Some(mapped) = snapshot.utf16_to_scalar(offset) else { return INVALID };
    *out = mapped;
    OK
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_byte_to_utf16(
    snapshot: *const Snapshot,
    offset: usize,
    out: *mut usize,
) -> i32 {
    // SAFETY: source and exclusive output storage remain live for this query.
    let (Some(snapshot), Some(out)) = (unsafe { snapshot.as_ref() }, unsafe { out.as_mut() })
    else { return INVALID };
    let Some(mapped) = snapshot.byte_to_utf16(offset) else { return INVALID };
    *out = mapped;
    OK
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_projection_open(snapshot: *const Snapshot) -> *mut SourceProjection {
    // SAFETY: the caller keeps the immutable source alive during construction.
    let Some(snapshot) = (unsafe { snapshot.as_ref() }) else { return ptr::null_mut() };
    Box::into_raw(Box::new(SourceProjection::new(snapshot.clone())))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_projection_try_open(snapshot: *const Snapshot) -> *mut SourceProjection {
    // SAFETY: the caller keeps this immutable snapshot live during the cache query.
    let Some(snapshot) = (unsafe { snapshot.as_ref() }) else { return ptr::null_mut() };
    SourceProjection::try_new(snapshot.clone()).map_or(ptr::null_mut(), |projection| {
        Box::into_raw(Box::new(projection))
    })
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_projection_close(projection: *mut SourceProjection) {
    if !projection.is_null() {
        // SAFETY: this owns the pointer returned by projection_open exactly once.
        drop(unsafe { Box::from_raw(projection) });
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_projection_matches(
    projection: *const SourceProjection,
    snapshot: *const Snapshot,
) -> bool {
    // SAFETY: non-null handles remain live throughout this immutable query.
    match (unsafe { projection.as_ref() }, unsafe { snapshot.as_ref() }) {
        (Some(projection), Some(snapshot)) => projection.matches(snapshot),
        _ => false,
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_projection_length(projection: *const SourceProjection) -> usize {
    // SAFETY: non-null handles remain live throughout this immutable query.
    unsafe { projection.as_ref() }.map_or(0, SourceProjection::len_scalars)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_projection_to_utf16(
    projection: *const SourceProjection,
    offset: usize,
    out: *mut usize,
) -> i32 {
    // SAFETY: the projection is live and out is null or exclusively writable.
    let (Some(projection), Some(out)) = (unsafe { projection.as_ref() }, unsafe { out.as_mut() })
    else {
        return INVALID;
    };
    let Some(mapped) = projection.scalar_to_utf16(offset) else { return INVALID };
    *out = mapped;
    OK
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_projection_from_utf16(
    projection: *const SourceProjection,
    offset: usize,
    out: *mut usize,
) -> i32 {
    // SAFETY: the projection is live and out is null or exclusively writable.
    let (Some(projection), Some(out)) = (unsafe { projection.as_ref() }, unsafe { out.as_mut() })
    else {
        return INVALID;
    };
    let Some(mapped) = projection.utf16_to_scalar(offset) else { return INVALID };
    *out = mapped;
    OK
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_line_count(snapshot: *const Snapshot) -> usize {
    // SAFETY: the caller keeps the immutable snapshot handle live.
    unsafe { snapshot.as_ref() }.map_or(0, Snapshot::line_count)
}

fn range_out(range: Option<Range<usize>>, out: &mut HickEditorRange) -> i32 {
    let Some(range) = range else { return INVALID };
    *out = HickEditorRange {
        start: range.start,
        end: range.end,
    };
    OK
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_line_utf16(
    snapshot: *const Snapshot,
    line: usize,
    out: *mut HickEditorRange,
) -> i32 {
    // SAFETY: the snapshot is live and out is either null or exclusively writable.
    let (Some(snapshot), Some(out)) = (unsafe { snapshot.as_ref() }, unsafe { out.as_mut() })
    else {
        return INVALID;
    };
    let range = line.checked_add(1).and_then(|end| {
        let bytes = snapshot.line_bytes(line..end)?;
        Some(snapshot.byte_to_utf16(bytes.start)?..snapshot.byte_to_utf16(bytes.end)?)
    });
    range_out(range, out)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_line_at(
    snapshot: *const Snapshot,
    utf16: usize,
    out: *mut usize,
) -> i32 {
    // SAFETY: the snapshot is live and out is either null or exclusively writable.
    let (Some(snapshot), Some(out)) = (unsafe { snapshot.as_ref() }, unsafe { out.as_mut() })
    else {
        return INVALID;
    };
    let Some(byte) = snapshot.utf16_to_byte(utf16) else {
        return INVALID;
    };
    *out = snapshot.rope.byte_to_line(byte);
    OK
}

fn byte_range(snapshot: &Snapshot, start: usize, end: usize) -> Option<Range<usize>> {
    if start > end {
        return None;
    }
    Some(snapshot.utf16_to_byte(start)?..snapshot.utf16_to_byte(end)?)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_utf8_range(
    snapshot: *const Snapshot,
    start: usize,
    end: usize,
    out: *mut HickEditorRange,
) -> i32 {
    // SAFETY: the snapshot is live and out is either null or exclusively writable.
    let (Some(snapshot), Some(out)) = (unsafe { snapshot.as_ref() }, unsafe { out.as_mut() })
    else {
        return INVALID;
    };
    range_out(byte_range(snapshot, start, end), out)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_read_utf8(
    snapshot: *const Snapshot,
    start: usize,
    end: usize,
    output: *mut u8,
    capacity: usize,
) -> i32 {
    // SAFETY: the caller keeps the immutable snapshot handle live.
    let Some(snapshot) = (unsafe { snapshot.as_ref() }) else {
        return INVALID;
    };
    let Some(len) = end.checked_sub(start) else {
        return INVALID;
    };
    if capacity < len || (len != 0 && output.is_null()) {
        return INVALID;
    }
    let Some(chunks) = snapshot.chunks(start..end) else {
        return INVALID;
    };
    let mut written = 0;
    for chunk in chunks.filter(|chunk| !chunk.is_empty()) {
        // SAFETY: chunks partition the validated range, the caller's output
        // has space for that whole range, and the output never aliases a chunk.
        unsafe {
            ptr::copy_nonoverlapping(chunk.as_ptr(), output.add(written), chunk.len());
        }
        written += chunk.len();
    }
    OK
}

type MatchObserver = unsafe extern "C" fn(*mut c_void, HickEditorRange) -> bool;

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_visit_literal_utf16(
    snapshot: *const Snapshot,
    start: usize,
    end: usize,
    needle: *const u8,
    len: usize,
    context: *mut c_void,
    visit: Option<MatchObserver>,
) -> i32 {
    // SAFETY: the immutable snapshot remains live for this synchronous call.
    let (Some(snapshot), Some(visit)) = (unsafe { snapshot.as_ref() }, visit) else {
        return INVALID;
    };
    // SAFETY: the caller's needle is readable for the supplied length.
    let Some(needle) = (unsafe { utf8(needle, len) }) else {
        return INVALID;
    };
    let searched = snapshot.visit_literal_matches_utf16(start..end, needle, |range| {
        // SAFETY: the caller keeps its visitor and context live until return.
        unsafe { visit(context, HickEditorRange { start: range.start, end: range.end }) }
    });
    if searched.is_some() { OK } else { INVALID }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_read_utf16(
    snapshot: *const Snapshot,
    start: usize,
    end: usize,
    output: *mut u16,
    capacity: usize,
) -> i32 {
    // SAFETY: a non-null snapshot is live for the duration of the read.
    let Some(snapshot) = (unsafe { snapshot.as_ref() }) else {
        return INVALID;
    };
    let Some(range) = byte_range(snapshot, start, end) else {
        return INVALID;
    };
    let len = end - start;
    if len > capacity || len > isize::MAX as usize / 2 || (len != 0 && output.is_null()) {
        return INVALID;
    }
    let Some(chunks) = snapshot.chunks(range) else {
        return INVALID;
    };
    for (index, unit) in chunks.flat_map(str::encode_utf16).enumerate() {
        // SAFETY: scalar boundaries were validated and their UTF-16 range
        // contains exactly len units. The caller supplied len writable units.
        unsafe { output.add(index).write(unit) };
    }
    OK
}

</host:copy>

An edit carries the snapshot used to place its selection. A stale result is
distinct from an invalid range so a caller can refresh its state. The Rust
buffer remains the single authority for the source.

<host:copy id="editor-c-edit">
#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_preview_replace(
    base: *const Snapshot,
    start: usize,
    end: usize,
    input: *const u8,
    len: usize,
) -> *mut Snapshot {
    // SAFETY: the caller retains the snapshot and provides readable UTF-8 for this call.
    let (Some(base), Some(text)) = (unsafe { base.as_ref() }, unsafe { utf8(input, len) }) else {
        return ptr::null_mut();
    };
    byte_range(base, start, end)
        .and_then(|bytes| base.replacing(bytes, text))
        .map_or(ptr::null_mut(), |next| Box::into_raw(Box::new(next)))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_replace(
    buffer: *mut Buffer,
    base: *const Snapshot,
    start: usize,
    end: usize,
    input: *const u8,
    len: usize,
) -> i32 {
    // SAFETY: the document is exclusively borrowed, the snapshot stays live
    // independently, and the input is readable for the duration of the call.
    let (Some(buffer), Some(base), Some(text)) = (
        unsafe { buffer.as_mut() },
        unsafe { base.as_ref() },
        unsafe { utf8(input, len) },
    ) else {
        return INVALID;
    };
    if !buffer.is_current(base) {
        return STALE;
    }
    let Some(bytes) = byte_range(base, start, end) else {
        return INVALID;
    };
    match buffer.replace(base, bytes, text) {
        Ok(_) => OK,
        Err(EditError::InvalidRange) => INVALID,
        Err(EditError::StaleSnapshot) => STALE,
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_restore(
    buffer: *mut Buffer,
    base: *const Snapshot,
    saved: *const Snapshot,
) -> i32 {
    // SAFETY: the caller exclusively borrows the buffer and retains both snapshots.
    let (Some(buffer), Some(base), Some(saved)) = (
        unsafe { buffer.as_mut() },
        unsafe { base.as_ref() },
        unsafe { saved.as_ref() },
    ) else {
        return INVALID;
    };
    match buffer.restore(base, saved) {
        Ok(()) => OK,
        Err(EditError::StaleSnapshot) => STALE,
        Err(EditError::InvalidRange) => INVALID,
    }
}


// The packed table is followed by the UTF-8 texts. Records contain two
// UTF-16 source offsets and the offset and length within the text payload.
unsafe fn packed_replacements<'a>(
    base: &Snapshot,
    input: *const u8,
    len: usize,
    count: usize,
) -> Option<Vec<(Range<usize>, &'a str)>> {
    let table_len = count.checked_mul(16)?;
    if input.is_null() || len > isize::MAX as usize || table_len > len {
        return None;
    }
    // SAFETY: the caller holds an input allocation with exactly len readable bytes.
    let (table, payload) = unsafe { slice::from_raw_parts(input, len) }.split_at(table_len);
    let mut edits = Vec::with_capacity(count);
    for record in table.chunks_exact(16) {
        let read = |field| u32::from_le_bytes(record[field..field + 4].try_into().unwrap()) as usize;
        let (start, end, offset, length) = (read(0), read(4), read(8), read(12));
        let replacement = str::from_utf8(payload.get(offset..offset.checked_add(length)?)?).ok()?;
        edits.push((base.utf16_to_byte(start)?..base.utf16_to_byte(end)?, replacement));
    }
    Some(edits)
}

// A group can validate packed edits against private ropes before publishing
// any of its sources. This shares the same parser and rules as a direct batch.
#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_preview_replace_utf16_many(
    base: *const Snapshot,
    input: *const u8,
    len: usize,
    count: usize,
) -> *mut Snapshot {
    let Some(base) = (unsafe { base.as_ref() }) else { return ptr::null_mut() };
    let Some(edits) = (unsafe { packed_replacements(base, input, len, count) }) else {
        return ptr::null_mut();
    };
    let mut draft = Buffer { current: base.clone() };
    if draft.replace_many(base, edits).is_err() {
        return ptr::null_mut();
    }
    Box::into_raw(Box::new(draft.snapshot()))
}

#[unsafe(no_mangle)]
pub(crate) unsafe extern "C" fn hick_editor_replace_utf16_many(
    buffer: *mut Buffer,
    base: *const Snapshot,
    input: *const u8,
    len: usize,
    count: usize,
) -> i32 {
    let (Some(buffer), Some(base)) = (unsafe { buffer.as_mut() }, unsafe { base.as_ref() }) else {
        return INVALID;
    };
    if !buffer.is_current(base) {
        return STALE;
    }
    let Some(edits) = (unsafe { packed_replacements(base, input, len, count) }) else {
        return INVALID;
    };
    match buffer.replace_many(base, edits) {
        Ok(()) => OK,
        Err(EditError::InvalidRange) => INVALID,
        Err(EditError::StaleSnapshot) => STALE,
    }
}

fn flat_linked_fields(
    fields: &[crate::linked_fields::FlatField],
) -> Vec<crate::linked_fields::LinkedField> {
    fields
        .iter()
        .enumerate()
        .map(|(ordinal, field)| field.with_identity(ordinal + 1))
        .collect()
}

// SAFETY: the caller retains a readable array of field_count elements.
unsafe fn read_linked_fields<'a, T>(fields: *const T, field_count: usize) -> Option<&'a [T]> {
    if fields.is_null() || field_count == 0 || field_count > crate::linked_fields::FIELD_LIMIT {
        return None;
    }
    Some(unsafe { slice::from_raw_parts(fields, field_count) })
}

unsafe fn validate_linked_draft(
    base: *const Snapshot,
    input: *const u8,
    len: usize,
    count: usize,
    fields: &[crate::linked_fields::LinkedField],
) -> bool {
    let Some(base) = (unsafe { base.as_ref() }) else {
        return false;
    };
    if count == 0 {
        return crate::linked_fields::fields_valid(base, fields);
    }
    if count > 10_000 {
        return false;
    }
    let Some(edits) = (unsafe { packed_replacements(base, input, len, count) }) else {
        return false;
    };
    let mut preview = Buffer {
        current: base.clone(),
    };
    preview.replace_many(base, edits).is_ok()
        && crate::linked_fields::fields_valid(&preview.snapshot(), fields)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_validate_linked_fields(
    base: *const Snapshot,
    input: *const u8,
    len: usize,
    count: usize,
    fields: *const crate::linked_fields::FlatField,
    field_count: usize,
) -> bool {
    let Some(fields) = (unsafe { read_linked_fields(fields, field_count) }) else {
        return false;
    };
    unsafe { validate_linked_draft(base, input, len, count, &flat_linked_fields(fields)) }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_validate_linked_fields_v2(
    base: *const Snapshot,
    input: *const u8,
    len: usize,
    count: usize,
    fields: *const crate::linked_fields::LinkedField,
    field_count: usize,
) -> bool {
    let Some(fields) = (unsafe { read_linked_fields(fields, field_count) }) else {
        return false;
    };
    unsafe { validate_linked_draft(base, input, len, count, fields) }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_plan_linked_edit(
    base: *const Snapshot,
    fields: *const crate::linked_fields::FlatField,
    field_count: usize,
    active: usize,
    range: HickEditorRange,
    input: *const u8,
    len: usize,
    next: *mut crate::linked_fields::FlatField,
    edits: *mut crate::linked_fields::LinkedReplacement,
    caret: *mut usize,
) -> usize {
    let (Some(base), Some(text), Some(fields)) = (
        unsafe { base.as_ref() },
        unsafe { utf8(input, len) },
        unsafe { read_linked_fields(fields, field_count) },
    ) else {
        return 0;
    };
    if next.is_null() || edits.is_null() || caret.is_null() {
        return 0;
    }
    let fields = flat_linked_fields(fields);
    let Some(plan) =
        crate::linked_fields::plan(base, &fields, active, range.start..range.end, text)
    else {
        return 0;
    };
    // Flat fields have no descendants to retire. The published ABI retains
    // its original record layout and writes exactly one next row per input.
    unsafe {
        for (ordinal, field) in plan.fields.into_iter().enumerate() {
            next.add(ordinal).write(field.into());
        }
        ptr::copy_nonoverlapping(plan.edits.as_ptr(), edits, plan.edits.len());
        caret.write(plan.caret);
    }
    plan.edits.len()
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_plan_linked_edit_v2(
    base: *const Snapshot,
    fields: *const crate::linked_fields::LinkedField,
    field_count: usize,
    active: usize,
    range: HickEditorRange,
    input: *const u8,
    len: usize,
    next: *mut crate::linked_fields::LinkedField,
    next_count: *mut usize,
    edits: *mut crate::linked_fields::LinkedReplacement,
    caret: *mut usize,
) -> usize {
    let (Some(base), Some(text), Some(fields)) = (
        unsafe { base.as_ref() },
        unsafe { utf8(input, len) },
        unsafe { read_linked_fields(fields, field_count) },
    ) else {
        return 0;
    };
    if next.is_null() || next_count.is_null() || edits.is_null() || caret.is_null() {
        return 0;
    }
    let Some(plan) = crate::linked_fields::plan(base, fields, active, range.start..range.end, text)
    else {
        return 0;
    };
    // The caller supplies two disjoint writable arrays, each with room for
    // field_count records. The plan can retire fields and never creates any.
    unsafe {
        ptr::copy_nonoverlapping(plan.fields.as_ptr(), next, plan.fields.len());
        next_count.write(plan.fields.len());
        ptr::copy_nonoverlapping(plan.edits.as_ptr(), edits, plan.edits.len());
        caret.write(plan.caret);
    }
    plan.edits.len()
}

// A computed plan may carry different UTF-8 text in each replacement. Keep
// that data owned until the native host has copied the one validated action.
struct TransformedPlan(Vec<u8>);

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_step_linked_fields(
    source: *const Snapshot, state: *const u8, len: usize, range: HickEditorRange, direction: i32,
) -> *mut TransformedPlan {
    let source = unsafe { source.as_ref() };
    if direction != 0 && source.is_none() { return ptr::null_mut(); }
    let Some(state) = (unsafe { utf8(state, len) }) else { return ptr::null_mut() };
    crate::linked_fields::computed::step(source, state.as_bytes(), range.start, range.end, direction)
        .map_or(ptr::null_mut(), |result| Box::into_raw(Box::new(TransformedPlan(result))))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_validate_transformed_fields(
    base: *const Snapshot, input: *const u8, len: usize, count: usize,
    fields: *const u8, fields_len: usize,
) -> bool {
    let (Some(base), Some(fields)) = (unsafe { base.as_ref() }, unsafe { utf8(fields, fields_len) }) else { return false };
    let Some(fields) = crate::linked_fields::computed::read(fields.as_bytes()) else { return false };
    if count == 0 { return crate::linked_fields::computed::valid(base, &fields); }
    if count > 10_000 { return false; }
    let Some(edits) = (unsafe { packed_replacements(base, input, len, count) }) else { return false };
    let mut preview = Buffer { current: base.clone() };
    preview.replace_many(base, edits).is_ok()
        && crate::linked_fields::computed::valid(&preview.snapshot(), &fields)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_plan_transformed_edit(
    base: *const Snapshot, fields: *const u8, fields_len: usize, active: usize,
    range: HickEditorRange, input: *const u8, len: usize,
) -> *mut TransformedPlan {
    let (Some(base), Some(fields), Some(text)) = (unsafe { base.as_ref() }, unsafe { utf8(fields, fields_len) },
        unsafe { utf8(input, len) }) else { return ptr::null_mut() };
    let Some(fields) = crate::linked_fields::computed::read(fields.as_bytes()) else { return ptr::null_mut() };
    crate::linked_fields::computed::plan(base, &fields, active, range.start..range.end, text)
        .map_or(ptr::null_mut(), |result| Box::into_raw(Box::new(TransformedPlan(result))))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_transformed_edit_json(plan: *const TransformedPlan, len: *mut usize) -> *const u8 {
    let (Some(plan), Some(len)) = (unsafe { plan.as_ref() }, unsafe { len.as_mut() }) else { return ptr::null() };
    *len = plan.0.len();
    plan.0.as_ptr()
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_transformed_edit_release(plan: *mut TransformedPlan) {
    if !plan.is_null() { drop(unsafe { Box::from_raw(plan) }); }
}
</host:copy>

The focused witness keeps a revision after closing its buffer. It also checks
that a split surrogate, a stale edit and an undersized output are rejected.

The scalar-coordinate witness distinguishes astral characters, combining marks,
CRLF and NUL with fixed expected boundaries. It checks invalid/null outputs and
split surrogates, then edits the document and closes its buffer while both old
and new snapshots remain usable. An empty snapshot still accepts its EOF zero.

The projection witnesses use mixed CRLF, bare CR/LF, NUL, combining and astral
input with fixed boundaries, then enumerate every string up to six scalars from
an ASCII/CR/LF/astral alphabet. An independent streaming boundary list checks
adjacent pairs, isolated CR and EOF against the indexed conversions. Keep
invalid outputs unchanged and test stale-revision admission and index lifetime
after releasing every source handle. Force every UTF-8 split of a repeated mixed
fixture, including an empty intervening chunk, plus scalar chunk widths one
through eight. Compare the chunk scanner's removed positions with a separate
character-by-character reference before testing coordinate queries.
Cache witnesses separately require cold/expired/locked lookups to return a miss,
retain independently owned handles, and verify hits across scalar-preserving
Unicode edits, tail edits, restores and safe batches. Compare every short
replacement with an independent streaming CRLF oracle; newly joined pairs,
split pairs and shifts before later pairs must never use an invalid vector.

## Propose delimiter edits from retained native source

The desktop hosts need a decision before returning from the native key
event. Read at most the configured prefix and the current row from the
immutable snapshot. Identify the entire Markdown region marker before
scanning the lexical prefix, and refuse selections that cross a row or
split CRLF or a Unicode scalar. The registry supplies the language's
string and comment rules. The result preserves anchor and caret order
and leaves the host responsible for composition, source admission and undo.

<host:copy id="editor-native-source-pair-policy">
mod source_pairs {
    use super::{HickEditorRange, INVALID, OK, Snapshot, utf8};
    use serde_json::Value;
    use std::{ops::Range, sync::OnceLock};

    const INSERT: u32 = 1;
    const SKIP: u32 = 2;
    const DELETE: u32 = 3;

    #[repr(C)]
    struct HickEditorSourcePair {
        open: usize,
        close: usize,
        opening: u32,
        closing: u32,
    }

    #[repr(C)]
    struct HickEditorSourcePairPlan {
        kind: u32,
        closing: u32,
        edit: HickEditorRange,
        selection: HickEditorRange,
    }

    struct PairRules {
        max_context: usize,
        max_line: usize,
        profiles: Vec<Value>,
    }

    impl PairRules {
        fn load() -> Option<Self> {
            let mut value: Value = serde_json::from_str(include_str!(
                "../../../apps/simple-contract/enter-rules.json"
            ))
            .ok()?;
            Some(Self {
                max_context: value["maxContext"].as_u64()?.try_into().ok()?,
                max_line: value["maxLine"].as_u64()?.try_into().ok()?,
                profiles: value["profiles"].take().as_array()?.to_vec(),
            })
        }

        fn profile(&self, path: &str) -> Option<&Value> {
            let name = path.rsplit(['/', '\\']).next()?;
            let hint = name.rsplit('.').next()?;
            self.profiles.iter().find(|profile| {
                strings(&profile["names"]).any(|alias| alias.eq_ignore_ascii_case(hint))
            })
        }
    }

    fn strings(value: &Value) -> impl Iterator<Item = &str> {
        value
            .as_array()
            .into_iter()
            .flatten()
            .filter_map(Value::as_str)
    }

    #[derive(Default)]
    struct LexicalState<'a> {
        terminator: Option<&'a str>,
    }

    impl<'a> LexicalState<'a> {
        fn scan(&mut self, mut tail: &'a str, profile: &'a Value) -> bool {
            let mut previous = String::new();
            while !tail.is_empty() {
                if let Some(end) = self.terminator {
                    if end.starts_with(['"', '\'', '`', '/']) && tail.starts_with('\\') {
                        let mut units = tail.chars();
                        units.next();
                        units.next();
                        tail = units.as_str();
                    } else if let Some(after) = tail.strip_prefix(end) {
                        self.terminator = None;
                        tail = after;
                    } else {
                        tail = &tail[tail.chars().next().unwrap().len_utf8()..];
                    }
                    continue;
                }

                let block = profile["blocks"]
                    .as_array()
                    .into_iter()
                    .flatten()
                    .find_map(|pair| {
                        let open = pair.get(0)?.as_str()?;
                        let close = pair.get(1)?.as_str()?;
                        (!open.is_empty() && !close.is_empty() && tail.starts_with(open))
                            .then_some((open, close))
                    });
                let literal = strings(&profile["multiline"])
                    .find(|mark| !mark.is_empty() && tail.starts_with(mark));
                if let Some((open, close)) = block
                    .or_else(|| literal.map(|mark| (mark, if mark == "[[" { "]]" } else { mark })))
                {
                    self.terminator = Some(close);
                    tail = &tail[open.len()..];
                    previous.push(' ');
                    continue;
                }
                if strings(&profile["comments"])
                    .any(|mark| !mark.is_empty() && tail.starts_with(mark))
                {
                    return false;
                }

                let first = tail.chars().next().unwrap();
                tail = &tail[first.len_utf8()..];
                if first == '/' && profile["regexLiterals"] == true && allows_regex_after(&previous)
                {
                    let Some(after) = end_of_literal(tail, '/', true) else {
                        self.terminator = Some("/");
                        return false;
                    };
                    tail = after;
                    previous.push('~');
                } else if profile["quotes"]
                    .as_str()
                    .is_some_and(|quotes| quotes.contains(first))
                {
                    if first == '\'' && profile["id"] == "rust" && !tail.contains('\'') {
                        previous.push(first);
                        continue;
                    }
                    let Some(after) = end_of_literal(tail, first, false) else {
                        self.terminator = Some(match first {
                            '"' => "\"",
                            '\'' => "'",
                            '`' => "`",
                            _ => return false,
                        });
                        return false;
                    };
                    tail = after;
                    previous.push('~');
                } else {
                    previous.push(first);
                }
            }
            self.terminator.is_none()
        }
    }

    fn allows_regex_after(previous: &str) -> bool {
        let previous = previous.trim_end();
        let Some(last) = previous.chars().next_back() else {
            return true;
        };
        "=(:,!&|?;{}[>".contains(last)
            || matches!(
                previous
                    .rsplit(|c: char| !c.is_alphanumeric() && c != '_')
                    .next(),
                Some("return" | "throw" | "yield" | "case")
            )
    }

    fn end_of_literal(text: &str, delimiter: char, regex: bool) -> Option<&str> {
        let mut chars = text.char_indices();
        let mut character_class = false;
        while let Some((offset, current)) = chars.next() {
            match current {
                '\\' => {
                    chars.next();
                }
                '[' if regex => character_class = true,
                ']' if regex => character_class = false,
                delimiter_found if delimiter_found == delimiter && !character_class => {
                    return Some(&text[offset + current.len_utf8()..]);
                }
                _ => {}
            }
        }
        None
    }

    struct Payload<'a> {
        name: &'a str,
        profile: Option<&'a Value>,
        scanner: LexicalState<'a>,
    }

    struct Regions<'a> {
        rules: &'a PairRules,
        markdown: bool,
        profile: Option<&'a Value>,
        scanner: LexicalState<'a>,
        payloads: Vec<Payload<'a>>,
        fence: Option<(u8, usize)>,
    }

    impl<'a> Regions<'a> {
        fn new(rules: &'a PairRules, path: &str) -> Self {
            let markdown = path.rsplit_once('.').is_some_and(|(_, extension)| {
                extension.eq_ignore_ascii_case("md") || extension.eq_ignore_ascii_case("markdown")
            });
            Self {
                rules,
                markdown,
                profile: rules.profile(path),
                scanner: LexicalState::default(),
                payloads: Vec::new(),
                fence: None,
            }
        }

        fn boundary(&mut self, row: &'a str) -> bool {
            if !self.markdown {
                return false;
            }
            let row = row.trim();
            let bytes = row.as_bytes();
            let fence = bytes
                .first()
                .copied()
                .filter(|mark| matches!(mark, b'`' | b'~'))
                .map(|mark| (mark, bytes.iter().take_while(|byte| **byte == mark).count()));
            if let Some((mark, length)) = self.fence {
                if fence.is_some_and(|(closing, count)| {
                    closing == mark && count >= length && row[count..].trim().is_empty()
                }) {
                    self.fence = None;
                    self.profile = None;
                    self.scanner = LexicalState::default();
                    return true;
                }
                return false;
            }
            if let Some((mark, count)) =
                fence.filter(|(_, count)| *count >= 3 && self.payloads.is_empty())
            {
                self.fence = Some((mark, count));
                let hint = row[count..].trim_start().split_ascii_whitespace().next();
                self.profile = hint.and_then(|hint| self.rules.profile(hint));
                self.scanner = LexicalState::default();
                return true;
            }
            if self.payloads.last().is_some_and(|body| {
                row.strip_prefix("</")
                    .and_then(|tail| tail.strip_prefix(body.name))
                    .is_some_and(|tail| tail.trim_start().starts_with('>'))
            }) {
                let body = self.payloads.pop().unwrap();
                self.profile = body.profile;
                self.scanner = body.scanner;
                return true;
            }
            let Some((name, hint)) = payload_at(row) else {
                return false;
            };
            self.payloads.push(Payload {
                name,
                profile: self.profile,
                scanner: std::mem::take(&mut self.scanner),
            });
            self.profile = hint.and_then(|hint| self.rules.profile(hint));
            true
        }
    }

    fn payload_at(row: &str) -> Option<(&str, Option<&str>)> {
        let row = row.strip_prefix('<')?;
        let name_end = row.find(|c: char| c.is_ascii_whitespace() || c == '>')?;
        let (name, mut attrs) = row.split_at(name_end);
        let (namespace, kind) = name.split_once(':')?;
        if namespace.is_empty()
            || !namespace
                .bytes()
                .all(|c| c.is_ascii_alphanumeric() || b"_.-".contains(&c))
            || !matches!(kind, "file" | "copy" | "cut" | "exec")
        {
            return None;
        }
        let mut hint = None;
        loop {
            attrs = attrs.trim_start();
            if attrs.starts_with("/>") {
                return None;
            }
            if attrs.starts_with('>') {
                return Some((name, hint));
            }
            let key_end = attrs.find(|c: char| c.is_ascii_whitespace() || c == '=')?;
            if key_end == 0 {
                return None;
            }
            let (key, value) = attrs.split_at(key_end);
            let value = value.trim_start().strip_prefix('=')?.trim_start();
            let quote = value.chars().next().filter(|c| matches!(c, '\'' | '"'))?;
            let rest = &value[quote.len_utf8()..];
            let end = rest.find(quote)?;
            if hint.is_none() && matches!(key, "path" | "language" | "lang") {
                hint = Some(&rest[..end]);
            }
            attrs = &rest[end + quote.len_utf8()..];
        }
    }

    fn opening_pair(key: char) -> Option<char> {
        match key {
            '(' => Some(')'),
            '[' => Some(']'),
            '{' => Some('}'),
            '\'' | '"' => Some(key),
            _ => None,
        }
    }

    fn snapshot_char(source: &Snapshot, offset: usize) -> Option<char> {
        let start = source.utf16_to_byte(offset)?;
        let end = source.utf16_to_byte(offset.checked_add(1)?)?;
        source.chunks(start..end)?.next()?.chars().next()
    }

    fn valid_pair(source: &Snapshot, pair: &HickEditorSourcePair) -> bool {
        let Some(opening) = char::from_u32(pair.opening) else {
            return false;
        };
        pair.open < pair.close
            && opening_pair(opening).map(u32::from) == Some(pair.closing)
            && snapshot_char(source, pair.open) == Some(opening)
            && snapshot_char(source, pair.close).map(u32::from) == Some(pair.closing)
    }

    fn make_plan(
        kind: u32,
        closing: u32,
        edit: Range<usize>,
        anchor: usize,
        caret: usize,
    ) -> HickEditorSourcePairPlan {
        HickEditorSourcePairPlan {
            kind,
            closing,
            edit: HickEditorRange {
                start: edit.start,
                end: edit.end,
            },
            selection: HickEditorRange {
                start: anchor,
                end: caret,
            },
        }
    }

    fn plan(
        source: &Snapshot,
        path: &str,
        anchor: usize,
        caret: usize,
        key: char,
        known: Option<&HickEditorSourcePair>,
    ) -> Option<HickEditorSourcePairPlan> {
        if known.is_none() && opening_pair(key).is_none() {
            return None;
        }
        static RULES: OnceLock<Option<PairRules>> = OnceLock::new();
        let rules = RULES.get_or_init(PairRules::load).as_ref()?;
        let from = anchor.min(caret);
        let to = anchor.max(caret);
        if from > rules.max_context {
            return None;
        }
        let start = source.utf16_to_byte(from)?;
        let end = source.utf16_to_byte(to)?;
        let row = source.rope.byte_to_line(start);
        let row_bytes = source.line_bytes(row..row + 1)?;
        let row_end = source.byte_to_utf16(row_bytes.end)?;
        let row_start = source.byte_to_utf16(row_bytes.start)?;
        if end > row_bytes.end || row_end - row_start > rules.max_line + 2 {
            return None;
        }
        let prefix: String = source.chunks(0..row_bytes.end)?.collect();
        let content_end = row_bytes.start
            + prefix[row_bytes.clone()]
                .trim_end_matches(['\r', '\n'])
                .len();
        if end > content_end
            || prefix[row_bytes.start..content_end].encode_utf16().count() > rules.max_line
        {
            return None;
        }

        if let Some(pair) =
            known.filter(|pair| from == to && pair.close == caret && valid_pair(source, pair))
        {
            if key == '\0' && pair.open.checked_add(1) == Some(caret) {
                return Some(make_plan(
                    DELETE,
                    0,
                    pair.open..caret + 1,
                    pair.open,
                    pair.open,
                ));
            }
            let escaped = matches!(key, '\'' | '"')
                && prefix.as_bytes()[..start]
                    .iter()
                    .rev()
                    .take_while(|c| **c == b'\\')
                    .count()
                    % 2
                    == 1;
            if !escaped && u32::from(key) == pair.closing {
                return Some(make_plan(SKIP, 0, caret..caret, caret + 1, caret + 1));
            }
        }

        let close = opening_pair(key)?;
        let mut region = Regions::new(rules, path);
        for previous in prefix[..row_bytes.start].split_terminator('\n') {
            let previous = previous.trim_end_matches('\r');
            if previous.encode_utf16().count() > rules.max_line {
                return None;
            }
            if !region.boundary(previous) {
                if let Some(profile) = region.profile {
                    region.scanner.scan(previous, profile);
                }
            }
        }
        if region.boundary(&prefix[row_bytes.start..content_end]) {
            return None;
        }
        let profile = region.profile?;
        if !region
            .scanner
            .scan(&prefix[row_bytes.start..start], profile)
        {
            return None;
        }

        let selected = &prefix[start..end];
        if matches!(key, '\'' | '"')
            && (!profile["quotes"].as_str()?.contains(key)
                || key == '\'' && profile["id"] == "rust"
                || selected.contains(key)
                || selected.is_empty()
                    && prefix[..start].chars().next_back().is_some_and(|previous| {
                        previous.is_alphanumeric() || previous == '_' || previous == '\\'
                    }))
        {
            return None;
        }
        if selected.is_empty()
            && prefix[end..content_end]
                .chars()
                .next()
                .is_some_and(|next| !next.is_whitespace() && !")]}:,;".contains(next))
        {
            return None;
        }
        Some(make_plan(
            INSERT,
            u32::from(close),
            from..to,
            anchor + 1,
            caret + 1,
        ))
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_plan_source_pair(
        source: *const Snapshot,
        path: *const u8,
        path_len: usize,
        anchor: usize,
        caret: usize,
        key: u32,
        known: *const HickEditorSourcePair,
        out: *mut HickEditorSourcePairPlan,
    ) -> i32 {
        // SAFETY: the caller retains the source, supplies readable nonaliasing
        // inputs and owns the writable output for the duration of this call.
        let (Some(source), Some(path), Some(key), Some(out)) = (
            unsafe { source.as_ref() },
            unsafe { utf8(path, path_len) },
            char::from_u32(key),
            unsafe { out.as_mut() },
        ) else {
            return INVALID;
        };
        if key != '\0' && !matches!(key, '(' | ')' | '[' | ']' | '{' | '}' | '\'' | '"') {
            return INVALID;
        }
        let Some(next) = plan(source, path, anchor, caret, key, unsafe { known.as_ref() }) else {
            return INVALID;
        };
        *out = next;
        OK
    }
</host:copy>

A closer can be skipped or deleted only when the host supplies the tracked
opening and closing positions and both characters still match the snapshot.
The focused tests distinguish a tracked empty pair from preexisting text and
exercise refused C calls with a sentinel output.

<host:copy id="editor-native-source-pair-tests">
    #[cfg(test)]
    mod native_source_pair_tests {
        use super::*;
        use crate::Buffer;
        use std::ptr;

        fn offset(text: &str, at: usize) -> usize {
            text[..at].encode_utf16().count()
        }

        fn selection(plan: &HickEditorSourcePairPlan) -> (usize, usize) {
            (plan.selection.start, plan.selection.end)
        }

        fn edit(plan: &HickEditorSourcePairPlan) -> (usize, usize) {
            (plan.edit.start, plan.edit.end)
        }

        #[test]
        fn native_source_pair_wraps_backward_selection_in_nested_crlf_payload() {
            let text = "Notes 🧪\r\n<h:file path=\"config.cpp\">\r\n<h:copy language=\"python\">\r\ncall(item)\r\n</h:copy>\r\nint later\r\n</h:file>";
            let source = Buffer::new(text).snapshot();
            let from = offset(text, text.find("item").unwrap());
            let pair = plan(&source, "notes.md", from + 4, from, '[', None).unwrap();
            assert_eq!(pair.kind, INSERT);
            assert_eq!(pair.closing, u32::from(']'));
            assert_eq!(edit(&pair), (from, from + 4));
            assert_eq!(selection(&pair), (from + 5, from + 1));
            let outer = offset(text, text.find("int later").unwrap() + "int later".len());
            assert!(plan(&source, "notes.md", outer, outer, '(', None).is_some());

            let close = offset(text, text.find("</h:copy>").unwrap());
            assert!(plan(&source, "notes.md", close, close, '(', None).is_none());
            assert!(plan(&source, "notes.md", from, close, '[', None).is_none());
            assert!(plan(&source, "notes.md", 0, 0, '(', None).is_none());
        }

        #[test]
        fn native_source_pair_refuses_invalid_boundaries_and_literal_regions() {
            for (path, text, at) in [
                ("script.ts", "return /foo", "return /foo".len()),
                ("main.py", "x = 1 # note", "x = 1 # note".len()),
                ("style.css", "/* note", "/* note".len()),
                ("main.py", "😀", 1),
                ("main.py", "x\r\n", 2),
            ] {
                let source = Buffer::new(text).snapshot();
                assert!(plan(&source, path, at, at, '(', None).is_none(), "{text}");
            }
            let source = Buffer::new("let x: &").snapshot();
            assert!(plan(&source, "main.rs", 8, 8, '\'', None).is_none());
            let source = Buffer::new(&"x".repeat(4097)).snapshot();
            assert!(plan(&source, "main.py", 4097, 4097, '(', None).is_none());
        }

        #[test]
        fn native_source_pair_skips_and_deletes_only_live_tracked_characters() {
            let tracked = HickEditorSourcePair {
                open: 4,
                close: 5,
                opening: u32::from('('),
                closing: u32::from(')'),
            };
            let source = Buffer::new("call()").snapshot();
            assert!(plan(&source, "main.py", 5, 5, ')', None).is_none());
            let skipped = plan(&source, "main.py", 5, 5, ')', Some(&tracked)).unwrap();
            assert_eq!(skipped.kind, SKIP);
            assert_eq!(selection(&skipped), (6, 6));
            let removed = plan(&source, "main.py", 5, 5, '\0', Some(&tracked)).unwrap();
            assert_eq!(removed.kind, DELETE);
            assert_eq!(edit(&removed), (4, 6));
            assert_eq!(selection(&removed), (4, 4));

            let changed = Buffer::new("call[)").snapshot();
            assert!(plan(&changed, "main.py", 5, 5, '\0', Some(&tracked)).is_none());
            let quoted = Buffer::new("\"\\\"").snapshot();
            let quote = HickEditorSourcePair {
                open: 0,
                close: 2,
                opening: 34,
                closing: 34,
            };
            assert!(plan(&quoted, "main.py", 2, 2, '"', Some(&quote)).is_none());
        }

        #[test]
        fn native_source_pair_ffi_refusal_leaves_output_unchanged() {
            let source = Buffer::new("call").snapshot();
            let mut out = make_plan(42, 34, 7..8, 15, 12);
            let path = b"sample.py";
            let result = unsafe {
                hick_editor_plan_source_pair(
                    &source,
                    path.as_ptr(),
                    path.len(),
                    50,
                    50,
                    40,
                    ptr::null(),
                    &mut out,
                )
            };
            assert_eq!(result, INVALID);
            assert_eq!(out.kind, 42);
            assert_eq!(edit(&out), (7, 8));
            assert_eq!(selection(&out), (15, 12));
            assert_eq!(
                unsafe {
                    hick_editor_plan_source_pair(
                        &source,
                        path.as_ptr(),
                        path.len(),
                        4,
                        4,
                        40,
                        ptr::null(),
                        &mut out,
                    )
                },
                OK
            );
            assert_eq!(out.kind, INSERT);
            assert_eq!(edit(&out), (4, 4));
        }
    }
}
</host:copy>

<host:copy id="editor-c-ownership-test">
#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn linked_field_abis_keep_flat_layout_and_return_the_nested_field_count() {
        use crate::linked_fields::{FlatField, LinkedField, LinkedReplacement};
        let source = Buffer::new("arg").snapshot();
        let edit = || HickEditorRange { start: 0, end: 3 };
        let text = b"x";
        let flat = [
            FlatField {
                from: 0,
                to: 3,
                index: 1,
            },
            FlatField {
                from: 3,
                to: 3,
                index: 0,
            },
        ];
        let mut updated = flat;
        let mut edits = [LinkedReplacement {
            from: 0,
            to: 0,
            copies: 0,
        }; 3];
        let mut caret = usize::MAX;
        // SAFETY: all input and output arrays are live, correctly laid out and disjoint.
        unsafe {
            assert!(hick_editor_validate_linked_fields(
                &source,
                ptr::null(),
                0,
                0,
                flat.as_ptr(),
                flat.len()
            ));
            assert_eq!(
                hick_editor_plan_linked_edit(
                    &source,
                    flat.as_ptr(),
                    flat.len(),
                    1,
                    edit(),
                    text.as_ptr(),
                    text.len(),
                    updated.as_mut_ptr(),
                    edits.as_mut_ptr(),
                    &mut caret
                ),
                1
            );
        }
        assert_eq!(
            updated,
            [
                FlatField {
                    from: 0,
                    to: 1,
                    index: 1
                },
                FlatField {
                    from: 1,
                    to: 1,
                    index: 0
                }
            ]
        );
        assert_eq!(caret, 1);

        let nested = [
            flat[0].with_identity(1),
            LinkedField {
                from: 0,
                to: 3,
                index: 2,
                id: 2,
                parent: 1,
            },
            flat[1].with_identity(3),
        ];
        let mut next = nested;
        let mut retained = usize::MAX;
        // SAFETY: as above, with separate space for the surviving row count.
        unsafe {
            assert!(hick_editor_validate_linked_fields_v2(
                &source,
                ptr::null(),
                0,
                0,
                nested.as_ptr(),
                nested.len()
            ));
            assert_eq!(
                hick_editor_plan_linked_edit_v2(
                    &source,
                    nested.as_ptr(),
                    nested.len(),
                    1,
                    edit(),
                    text.as_ptr(),
                    text.len(),
                    next.as_mut_ptr(),
                    &mut retained,
                    edits.as_mut_ptr(),
                    &mut caret
                ),
                1
            );
        }
        assert_eq!(retained, 2);
        assert_eq!(
            next[..retained],
            [updated[0].with_identity(1), updated[1].with_identity(3)]
        );
    }

    #[test]
    fn packed_utf16_batch_commits_once_and_rejects_invalid_or_stale_ranges() {
        fn input(second_start: u32) -> Vec<u8> {
            let mut table = Vec::new();
            for field in [0_u32, 1, 0, 1, second_start, 3, 1, 4] {
                table.extend(field.to_le_bytes());
            }
            table.extend("z🐝".as_bytes());
            table
        }

        let mut buffer = Buffer::new("a😀\r\n");
        let base = buffer.snapshot();
        let invalid = input(2);
        let overlapping = input(0);
        let valid = input(1);
        // SAFETY: the retained snapshot and input allocations outlive the
        // calls and the buffer is exclusively held for each transaction.
        unsafe {
            for bytes in [&invalid, &overlapping] {
                assert!(hick_editor_preview_replace_utf16_many(&base, bytes.as_ptr(), bytes.len(), 2).is_null());
                assert_eq!(
                    hick_editor_replace_utf16_many(&mut buffer, &base, bytes.as_ptr(), bytes.len(), 2),
                    INVALID,
                );
                assert!(buffer.is_current(&base));
            }
            assert_eq!(
                hick_editor_replace_utf16_many(&mut buffer, &base, valid.as_ptr(), 31, 2),
                INVALID,
            );
            assert!(buffer.is_current(&base));
            let draft = hick_editor_preview_replace_utf16_many(&base, valid.as_ptr(), valid.len(), 2);
            assert!(!draft.is_null());
            assert!(buffer.is_current(&base));
            assert_eq!((*draft).chunks(0..(*draft).len_bytes()).unwrap().collect::<String>(), "z🐝\r\n");
            hick_editor_release(draft);
            assert_eq!(
                hick_editor_replace_utf16_many(&mut buffer, &base, valid.as_ptr(), valid.len(), 2),
                OK,
            );
            assert_eq!(
                hick_editor_replace_utf16_many(&mut buffer, &base, valid.as_ptr(), valid.len(), 2),
                STALE,
            );
        }
        let next = buffer.snapshot();
        assert_eq!(next.chunks(0..next.len_bytes()).unwrap().collect::<String>(), "z🐝\r\n");
        assert_eq!(base.chunks(0..base.len_bytes()).unwrap().collect::<String>(), "a😀\r\n");
    }

    #[test]
    fn direct_change_ffi_receipt_refuses_misses_without_partial_outputs() {
        let mut buffer = Buffer::new("a🐝\r\n");
        let before = buffer.snapshot();
        buffer.replace(&before, 1..5, "👝e\u{301}").unwrap();
        let after = buffer.snapshot();
        let unrelated = Buffer::new("a🐝\r\n").snapshot();
        let mut removed = HickEditorRange { start: 71, end: 72 };
        let mut inserted = HickEditorRange { start: 81, end: 82 };
        // SAFETY: all snapshots and distinct output storage remain live.
        unsafe {
            for (new, old) in [(&after as *const _, &unrelated as *const _),
                              (&after, &after), (ptr::null(), &before), (&after, ptr::null())] {
                assert_eq!(hick_editor_snapshot_change(new, old, &mut removed, &mut inserted), INVALID);
                assert_eq!((removed.start, removed.end, inserted.start, inserted.end), (71,72,81,82));
            }
            assert_eq!(hick_editor_snapshot_change(&after, &before, ptr::null_mut(), &mut inserted), INVALID);
            assert_eq!(hick_editor_snapshot_change(&after, &before, &mut removed, ptr::null_mut()), INVALID);
            let same = &mut removed as *mut _;
            assert_eq!(hick_editor_snapshot_change(&after, &before, same, same), INVALID);
            assert_eq!((removed.start, removed.end, inserted.start, inserted.end), (71,72,81,82));
            assert_eq!(hick_editor_snapshot_change(&after, &before, &mut removed, &mut inserted), OK);
            assert_eq!((removed.start, removed.end, inserted.start, inserted.end), (1,5,1,8));
            buffer.restore(&after, &before).unwrap();
            let restored = buffer.snapshot();
            assert_eq!(hick_editor_snapshot_change(&restored, &after, &mut removed, &mut inserted), OK);
            assert_eq!((removed.start, removed.end, inserted.start, inserted.end), (1,8,1,5));
            buffer.restore(&restored, &unrelated).unwrap();
            assert_eq!(hick_editor_snapshot_change(&buffer.snapshot(), &restored, &mut removed, &mut inserted), INVALID);
            assert_eq!((removed.start, removed.end, inserted.start, inserted.end), (1,8,1,5));
        }
    }

    #[test]
    fn source_projection_preserves_crlf_boundaries_and_retained_revision() {
        let text = "a\r\n🐝\rX\n\0e\u{301}\r\n";
        // SAFETY: owned handles and exclusive output locals remain valid until release.
        unsafe {
            let buffer = hick_editor_open(text.as_ptr(), text.len());
            let source = hick_editor_snapshot(buffer);
            let projection = hick_editor_projection_open(source);
            assert!(!projection.is_null());
            assert!(hick_editor_projection_matches(projection, source));
            assert_eq!(hick_editor_projection_length(projection), 10);
            for (scalar, utf16) in [0, 1, 3, 5, 6, 7, 8, 9, 10, 11, 13].into_iter().enumerate() {
                let mut mapped = usize::MAX;
                assert_eq!(hick_editor_projection_to_utf16(projection, scalar, &mut mapped), OK);
                assert_eq!(mapped, utf16);
                assert_eq!(hick_editor_projection_from_utf16(projection, utf16, &mut mapped), OK);
                assert_eq!(mapped, scalar);
            }
            for utf16 in [2, 4, 12, 14, usize::MAX] {
                let mut unchanged = 42;
                assert_eq!(hick_editor_projection_from_utf16(projection, utf16, &mut unchanged), INVALID);
                assert_eq!(unchanged, 42);
            }
            let mut unchanged = 42;
            assert_eq!(hick_editor_projection_to_utf16(projection, 11, &mut unchanged), INVALID);
            assert_eq!(hick_editor_projection_to_utf16(ptr::null(), 0, &mut unchanged), INVALID);
            assert_eq!(hick_editor_projection_from_utf16(ptr::null(), 0, &mut unchanged), INVALID);
            assert_eq!(unchanged, 42);
            assert_eq!(hick_editor_projection_to_utf16(projection, 0, ptr::null_mut()), INVALID);
            assert_eq!(hick_editor_projection_from_utf16(projection, 0, ptr::null_mut()), INVALID);
            assert!(hick_editor_projection_open(ptr::null()).is_null());
            assert_eq!(hick_editor_projection_length(ptr::null()), 0);
            assert!(!hick_editor_projection_matches(projection, ptr::null()));
            assert!(!hick_editor_projection_matches(ptr::null(), source));
            assert_eq!(hick_editor_replace(buffer, source, 1, 3, b"\n".as_ptr(), 1), OK);
            let changed = hick_editor_snapshot(buffer);
            assert!(!hick_editor_projection_matches(projection, changed));
            hick_editor_release(changed);
            hick_editor_release(source);
            hick_editor_close(buffer);
            assert_eq!(hick_editor_projection_to_utf16(projection, 10, &mut unchanged), OK);
            assert_eq!(unchanged, 13);
            hick_editor_projection_close(projection);
            hick_editor_projection_close(ptr::null_mut());
        }
    }

    fn assert_source_projection(text: &str, projection: &SourceProjection) {
        let mut boundaries = vec![0];
        let mut chars = text.chars().peekable();
        let mut utf16 = 0;
        while let Some(character) = chars.next() {
            utf16 += character.len_utf16();
            if character == '\r' && chars.peek() == Some(&'\n') {
                chars.next();
                utf16 += 1;
            }
            boundaries.push(utf16);
        }
        assert_eq!(projection.len_scalars(), boundaries.len() - 1, "{text:?}");
        for (scalar, utf16) in boundaries.iter().copied().enumerate() {
            assert_eq!(projection.scalar_to_utf16(scalar), Some(utf16), "{text:?}");
        }
        for at in 0..=utf16 {
            assert_eq!(projection.utf16_to_scalar(at), boundaries.iter().position(|offset| *offset == at), "{text:?}");
        }
    }

    #[test]
    fn source_projection_try_open_keeps_weak_cache_and_never_waits_for_lock() {
        // SAFETY: every owned handle is released once and sources stay live during calls.
        unsafe {
            assert!(hick_editor_projection_try_open(ptr::null()).is_null());
            for text in ["", "head\r\n🐝"] {
                let buffer = hick_editor_open(text.as_ptr(), text.len());
                let source = hick_editor_snapshot(buffer);
                assert!(hick_editor_projection_try_open(source).is_null());
                let first = hick_editor_projection_open(source);
                let second = hick_editor_projection_try_open(source);
                assert!(!second.is_null() && second != first);
                assert!(hick_editor_projection_matches(second, source));
                let source_ref = &*source;
                let busy = source_ref.rope.projection.lock().unwrap();
                assert!(hick_editor_projection_try_open(source).is_null());
                drop(busy);
                hick_editor_projection_close(first);
                assert_source_projection(text, &*second);
                hick_editor_projection_close(second);
                // Snapshot ownership alone must not retain the index allocation.
                assert!(hick_editor_projection_try_open(source).is_null());
                let rebuilt = hick_editor_projection_open(source);
                assert_source_projection(text, &*rebuilt);
                hick_editor_projection_close(rebuilt);
                hick_editor_release(source);
                hick_editor_close(buffer);
            }
        }
    }

    #[test]
    fn source_projection_live_cache_reuses_only_verified_single_edits_and_restore() {
        for (text, range, replacement, reusable) in [
            ("A\rX\nB", 2..3, "Q", true),
            ("A\rX\nB", 2..3, "", false),
            ("A\r\nB", 0..1, "🐝", true),
            ("A\r\nB", 0..0, "x", false),
            ("A\r\nB", 4..4, "x", true),
            ("A\r\nB", 3..4, "", true),
            ("A\r\nB", 1..2, "", false),
            ("A\r\nB", 2..2, "x", false),
            ("\r", 1..1, "\n", false),
            ("\n", 0..0, "\r", false),
            ("ab", 0..2, "\r\n", false),
            ("ab", 0..2, "🐝\n", true),
            ("🐝X\n", 0..4, "a", true),
            ("ab", 1..1, "", true),
        ] {
            let mut buffer = Buffer::new(text);
            let before = buffer.snapshot();
            let retained = SourceProjection::new(before.clone());
            let expected = format!("{}{}{}", &text[..range.start], replacement, &text[range.end..]);
            buffer.replace(&before, range, replacement).unwrap();
            let after = buffer.snapshot();
            let fast = SourceProjection::try_new(after.clone());
            assert_eq!(fast.is_some(), reusable, "{text:?} -> {expected:?}");
            let projection = fast.unwrap_or_else(|| SourceProjection::new(after.clone()));
            assert_source_projection(&expected, &projection);
            buffer.restore(&after, &before).unwrap();
            let restored = buffer.snapshot();
            assert!(!retained.matches(&restored));
            assert_source_projection(text, &SourceProjection::try_new(restored).unwrap());
        }
    }

    #[test]
    fn source_projection_live_cache_checks_intermediate_batch_boundaries() {
        for (text, edits, expected, reusable) in [
            ("ab", vec![(0..1, "\r"), (1..2, "\n")], "\r\n", false),
            ("ab", vec![(0..0, "\r"), (0..0, "\n")], "\r\nab", false),
            ("A\r\nB", vec![(0..1, "🐝"), (3..4, "Q")], "🐝\r\nQ", true),
            ("a\rX\nb", vec![(0..1, "Q"), (2..3, "")], "Q\r\nb", false),
            ("ab\ncd", vec![(0..1, "🐝"), (3..5, "z\n")], "🐝b\nz\n", true),
        ] {
            let mut buffer = Buffer::new(text);
            let before = buffer.snapshot();
            let retained = SourceProjection::new(before.clone());
            buffer.replace_many(&before, edits).unwrap();
            let after = buffer.snapshot();
            let fast = SourceProjection::try_new(after.clone());
            assert_eq!(fast.is_some(), reusable, "{text:?}");
            assert_source_projection(expected, &fast.unwrap_or_else(|| SourceProjection::new(after.clone())));
            assert_source_projection(text, &retained);
        }
    }

    #[test]
    fn source_projection_worker_cache_cannot_publish_into_a_later_revision() {
        use std::sync::{Arc, Barrier};
        let text = "a\rX\n🐝 ".repeat(1024);
        let mut buffer = Buffer::new(&text);
        let before = buffer.snapshot();
        let gate = Arc::new(Barrier::new(2));
        let worker_source = before.clone();
        let worker_gate = gate.clone();
        let worker = std::thread::spawn(move || {
            worker_gate.wait();
            SourceProjection::new(worker_source)
        });
        buffer.replace(&before, 1..3, "\r\n").unwrap();
        let after = buffer.snapshot();
        gate.wait();
        let old = worker.join().unwrap();
        assert!(old.matches(&before));
        assert!(!old.matches(&after));
        assert!(SourceProjection::try_new(after.clone()).is_none());
        let expected = format!("{}{}{}", &text[..1], "\r\n", &text[3..]);
        assert_source_projection(&text, &old);
        assert_source_projection(&expected, &SourceProjection::new(after));
    }

    #[test]
    fn source_projection_live_cache_matches_all_short_replacements() {
        for len in 0..=4 {
            for encoded in 0..4usize.pow(len) {
                let mut digits = encoded;
                let text: String = (0..len).map(|_| {
                    let character = ['a', '\r', '\n', '🐝'][digits % 4];
                    digits /= 4;
                    character
                }).collect();
                let mut buffer = Buffer::new(&text);
                let before = buffer.snapshot();
                let _retained = SourceProjection::new(before.clone());
                let boundaries: Vec<_> = text.char_indices().map(|(at, _)| at)
                    .chain(std::iter::once(text.len())).collect();
                for &start in &boundaries {
                    for &end in boundaries.iter().filter(|end| **end >= start) {
                        for replacement in ["", "a", "\r", "\n", "\r\n", "🐝", "e\u{301}", "\0"] {
                            let current = buffer.snapshot();
                            buffer.replace(&current, start..end, replacement).unwrap();
                            let after = buffer.snapshot();
                            let projection = SourceProjection::try_new(after.clone())
                                .unwrap_or_else(|| SourceProjection::new(after.clone()));
                            let expected = format!("{}{}{}", &text[..start], replacement, &text[end..]);
                            assert_source_projection(&expected, &projection);
                            buffer.restore(&after, &before).unwrap();
                        }
                    }
                }
            }
        }
    }

    #[test]
    fn source_projection_chunk_partitions_preserve_crlf_scalar_positions() {
        let source = "😀\r\n\r\r\n\0e\u{301}\n\r🐝\r\n".repeat(128);
        let mut previous_cr = false;
        let expected: Vec<_> = source.chars().enumerate().filter_map(|(at, character)| {
            let inside = previous_cr && character == '\n';
            previous_cr = character == '\r';
            inside.then_some(at)
        }).collect();
        let boundaries: Vec<_> = source.char_indices().map(|(at, _)| at)
            .chain(std::iter::once(source.len())).collect();
        for &split in &boundaries {
            let chunks = [&source[..split], "", &source[split..]];
            assert_eq!(SourceProjection::crlf_positions(chunks.into_iter()), expected, "split {split}");
        }
        for width in 1..=8 {
            let chunks = (0..boundaries.len() - 1).step_by(width).map(|start| {
                &source[boundaries[start]..boundaries[(start + width).min(boundaries.len() - 1)]]
            });
            assert_eq!(SourceProjection::crlf_positions(chunks), expected, "width {width}");
        }
    }

    #[test]
    fn source_projection_matches_all_short_line_ending_sequences() {
        for len in 0..=6 {
            for encoded in 0..4usize.pow(len) {
                let mut digits = encoded;
                let source: String = (0..len).map(|_| {
                    let character = ['a', '\r', '\n', '🐝'][digits % 4];
                    digits /= 4;
                    character
                }).collect();
                let projection = SourceProjection::new(Buffer::new(&source).snapshot());
                let mut boundaries = vec![0];
                let mut chars = source.chars().peekable();
                let mut utf16 = 0;
                while let Some(character) = chars.next() {
                    utf16 += character.len_utf16();
                    if character == '\r' && chars.peek() == Some(&'\n') {
                        chars.next(); utf16 += 1;
                    }
                    boundaries.push(utf16);
                }
                assert_eq!(projection.len_scalars(), boundaries.len() - 1, "{source:?}");
                for (scalar, utf16) in boundaries.iter().copied().enumerate() {
                    assert_eq!(projection.scalar_to_utf16(scalar), Some(utf16), "{source:?}");
                }
                for utf16 in 0..=utf16 {
                    assert_eq!(projection.utf16_to_scalar(utf16), boundaries.iter().position(|at| *at == utf16), "{source:?}");
                }
            }
        }
    }

    #[test]
    fn scalar_coordinates_keep_authored_boundaries_after_edits_and_buffer_close() {
        let text = "A\r\n🐝e\u{0301}\0";
        // SAFETY: all handles are retained until release; outputs are live exclusive locals.
        unsafe {
            let buffer = hick_editor_open(text.as_ptr(), text.len());
            assert!(!buffer.is_null());
            let base = hick_editor_snapshot(buffer);
            assert_eq!(hick_editor_scalar_length(base), 7);
            assert_eq!(hick_editor_utf16_length(base), 8);
            for (byte, utf16) in [(0,0), (1,1), (2,2), (3,3), (7,5), (8,6), (10,7), (11,8)] {
                let mut mapped = usize::MAX;
                assert_eq!(hick_editor_byte_to_utf16(base, byte, &mut mapped), OK);
                assert_eq!(mapped, utf16);
            }
            for byte in [4,5,6,9,12,usize::MAX] {
                let mut mapped = 42;
                assert_eq!(hick_editor_byte_to_utf16(base, byte, &mut mapped), INVALID);
                assert_eq!(mapped, 42);
            }
            let mut byte_sentinel = 42;
            assert_eq!(hick_editor_byte_to_utf16(ptr::null(), 0, &mut byte_sentinel), INVALID);
            assert_eq!(byte_sentinel, 42);
            assert_eq!(hick_editor_byte_to_utf16(base, 0, ptr::null_mut()), INVALID);
            let boundaries = [0, 1, 2, 3, 5, 6, 7, 8];
            for (scalar, utf16) in boundaries.into_iter().enumerate() {
                let mut mapped = usize::MAX;
                assert_eq!(hick_editor_scalar_to_utf16(base, scalar, &mut mapped), OK);
                assert_eq!(mapped, utf16);
                assert_eq!(hick_editor_utf16_to_scalar(base, utf16, &mut mapped), OK);
                assert_eq!(mapped, scalar);
            }
            for utf16 in [4, 9, usize::MAX] {
                let mut untouched = 42;
                assert_eq!(hick_editor_utf16_to_scalar(base, utf16, &mut untouched), INVALID);
                assert_eq!(untouched, 42);
            }
            let mut untouched = 42;
            assert_eq!(hick_editor_scalar_to_utf16(base, 8, &mut untouched), INVALID);
            assert_eq!(untouched, 42);
            assert_eq!(hick_editor_scalar_to_utf16(ptr::null(), 0, &mut untouched), INVALID);
            assert_eq!(hick_editor_utf16_to_scalar(ptr::null(), 0, &mut untouched), INVALID);
            assert_eq!(untouched, 42);
            assert_eq!(hick_editor_scalar_to_utf16(base, 0, ptr::null_mut()), INVALID);
            assert_eq!(hick_editor_utf16_to_scalar(base, 0, ptr::null_mut()), INVALID);
            assert_eq!(hick_editor_scalar_length(ptr::null()), 0);
            assert_eq!(hick_editor_replace(buffer, base, 3, 5, b"X".as_ptr(), 1), OK);
            let edited = hick_editor_snapshot(buffer);
            hick_editor_close(buffer);
            let mut mapped = usize::MAX;
            assert_eq!(hick_editor_scalar_to_utf16(base, 4, &mut mapped), OK);
            assert_eq!(mapped, 5);
            assert_eq!(hick_editor_byte_to_utf16(base, 7, &mut mapped), OK);
            assert_eq!(mapped, 5);
            assert_eq!(hick_editor_byte_to_utf16(edited, 4, &mut mapped), OK);
            assert_eq!(mapped, 4);
            assert_eq!(hick_editor_scalar_to_utf16(edited, 4, &mut mapped), OK);
            assert_eq!(mapped, 4);
            assert_eq!(hick_editor_scalar_length(edited), 7);
            hick_editor_release(edited);
            hick_editor_release(base);
            let empty = hick_editor_open(ptr::null(), 0);
            let empty_base = hick_editor_snapshot(empty);
            assert_eq!(hick_editor_scalar_length(empty_base), 0);
            assert_eq!(hick_editor_scalar_to_utf16(empty_base, 0, &mut mapped), OK);
            assert_eq!(mapped, 0);
            assert_eq!(hick_editor_utf16_to_scalar(empty_base, 0, &mut mapped), OK);
            assert_eq!(mapped, 0);
            hick_editor_close(empty);
            hick_editor_release(empty_base);
        }
    }

    #[test]
    fn handles_keep_old_text_readable_and_refuse_invalid_or_stale_edits() {
        let text = "😀\0\r\n";
        // SAFETY: these owned handles stay live until released below; all
        // passed byte slices and writable outputs span their declared lengths.
        unsafe {
            let buffer = hick_editor_open(text.as_ptr(), text.len());
            assert!(!buffer.is_null());
            let version = hick_editor_snapshot(buffer);
            let same = hick_editor_snapshot(buffer);
            assert!(hick_editor_snapshot_matches(version, same));
            hick_editor_release(same);
            assert_eq!(hick_editor_utf16_length(version), 5);
            assert_eq!(hick_editor_line_count(version), 2);
            assert_eq!(
                hick_editor_replace(buffer, version, 0, 1, ptr::null(), 0),
                INVALID
            );
            assert_eq!(
                hick_editor_replace(buffer, version, 0, 2, ptr::null(), 0),
                OK
            );
            assert_eq!(
                hick_editor_replace(buffer, version, 0, 2, ptr::null(), 0),
                STALE
            );
            let next = hick_editor_snapshot(buffer);
            assert!(!hick_editor_snapshot_matches(version, next));
            hick_editor_release(next);
            hick_editor_close(buffer);

            let mut bytes = [0; 7];
            assert_eq!(
                hick_editor_read_utf8(version, 0, 7, bytes.as_mut_ptr(), 6),
                INVALID
            );
            assert_eq!(bytes, [0; 7]);
            assert_eq!(
                hick_editor_read_utf8(version, 0, 7, bytes.as_mut_ptr(), 7),
                OK
            );
            assert_eq!(bytes, text.as_bytes());
            let mut units = [0; 5];
            assert_eq!(hick_editor_read_utf16(version, 1, 5, units.as_mut_ptr(), 5), INVALID);
            assert_eq!(hick_editor_read_utf16(version, 0, 5, units.as_mut_ptr(), 4), INVALID);
            assert_eq!(units, [0; 5]);
            assert_eq!(hick_editor_read_utf16(version, 0, 5, units.as_mut_ptr(), 5), OK);
            assert_eq!(String::from_utf16(&units).unwrap(), text);
            assert_eq!(hick_editor_read_utf16(version, 5, 5, ptr::null_mut(), 0), OK);
            hick_editor_release(version);
        }
    }
}
</host:copy>

Give callers one versioned-in-source header with matching ownership,
coordinate, buffer and result conventions. Build the static archive explicitly
when linking a host. The normal Rust build can leave the C feature disabled.

<host:copy id="editor-c-header">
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
</host:copy>

## Use one replica ABI across native and browser hosts

The optional collaboration build exposes the same rope snapshots as a plain
buffer. Use UTF-16 boundaries when editing or resolving a relative position.
The host supplies a 32-bit actor ID for compatibility with the room's Yrs v1
decoder. Copy each returned binary response before releasing its allocation.
A failed request keeps the last readable snapshot.
Expose the joining-history replacement on WebAssembly as well as native hosts.
Each call still publishes its own update immediately; only actor-local Undo
capture joins the preceding action. Browser hosts detect this optional export
before offering grouped history with an older archive.

Native hosts may associate selection data with an opaque local history token.
The two read-only token queries return zero for a null replica. Use the token
reported after replay, rather than assuming that the previously peeked item was
popped: Yrs can skip an item already removed by a peer. The focused C-boundary
witness below checks null refusal and identity across an inverse action.

<host:copy id="editor-browser-wasm-collaboration">
#[cfg(feature = "collaboration")]
mod replica {
    use super::HickEditorRange;
    use crate::{
        Snapshot,
        collaboration::{Affinity, Collaboration},
    };
    use std::{ffi::c_void, ops::Range, ptr, slice, str};

    type ReplicaObserver = unsafe extern "C" fn(*mut c_void, HickEditorRange, *const u8, usize);

    fn report_changes(changes: Vec<(Range<usize>, String)>, context: *mut c_void, observe: ReplicaObserver) {
        for (range, text) in changes {
            let range = HickEditorRange { start: range.start, end: range.end };
            // SAFETY: the caller bounds the context's lifetime and does not reenter the replica.
            unsafe { observe(context, range, text.as_ptr(), text.len()) };
        }
    }

    // SAFETY: ABI callers provide readable memory for the duration of the call.
    unsafe fn input<'a>(data: *const u8, len: usize) -> Option<&'a [u8]> {
        if len == 0 {
            return Some(&[]);
        }
        if data.is_null() || len > isize::MAX as usize {
            return None;
        }
        Some(unsafe { slice::from_raw_parts(data, len) })
    }

    fn blob(bytes: Option<Vec<u8>>) -> *mut Vec<u8> {
        bytes.map_or(ptr::null_mut(), |bytes| Box::into_raw(Box::new(bytes)))
    }

    #[unsafe(no_mangle)]
    extern "C" fn hick_editor_replica_open(client_id: u32) -> *mut Collaboration {
        Box::into_raw(Box::new(Collaboration::with_client_id(client_id)))
    }

    #[unsafe(no_mangle)]
    extern "C" fn hick_editor_replica_open_with_history(client_id: u32) -> *mut Collaboration {
        let mut replica = Collaboration::with_client_id(client_id);
        replica.enable_local_history();
        Box::into_raw(Box::new(replica))
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_can_replay_history(
        replica: *const Collaboration,
        backward: bool,
    ) -> bool {
        // SAFETY: the caller retains the replica for this query.
        unsafe { replica.as_ref() }.is_some_and(|replica| replica.can_replay_history(backward))
    }

    #[cfg(not(target_family = "wasm"))]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_history_token(
        replica: *const Collaboration,
        backward: bool,
    ) -> u64 {
        // SAFETY: the caller retains this replica for the query.
        unsafe { replica.as_ref() }.map_or(0, |replica| replica.history_token(backward))
    }

    #[cfg(not(target_family = "wasm"))]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_replayed_history_token(
        replica: *const Collaboration,
    ) -> u64 {
        // SAFETY: the caller retains this replica for the query.
        unsafe { replica.as_ref() }.map_or(0, Collaboration::replayed_history_token)
    }

    #[cfg(not(target_family = "wasm"))]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_replay_history(
        replica: *mut Collaboration,
        backward: bool,
    ) -> *mut Vec<u8> {
        // SAFETY: the caller owns the replica exclusively during replay.
        let Some(replica) = (unsafe { replica.as_mut() }) else {
            return ptr::null_mut();
        };
        blob(replica.replay_history(backward).ok())
    }

    #[cfg(not(target_family = "wasm"))]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_replay_history_observed(
        replica: *mut Collaboration,
        backward: bool,
        context: *mut c_void,
        observe: Option<ReplicaObserver>,
    ) -> *mut Vec<u8> {
        let (Some(replica), Some(observe)) = (unsafe { replica.as_mut() }, observe) else {
            return ptr::null_mut();
        };
        let Ok((packet, changes)) = replica.replay_history_mapped(backward, |_, range, text| (range, text.to_owned())) else {
            return ptr::null_mut();
        };
        report_changes(changes, context, observe);
        blob(Some(packet))
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_close(replica: *mut Collaboration) {
        if !replica.is_null() {
            drop(unsafe { Box::from_raw(replica) });
        }
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_snapshot(
        replica: *const Collaboration,
    ) -> *mut Snapshot {
        unsafe { replica.as_ref() }.map_or(ptr::null_mut(), |replica| {
            Box::into_raw(Box::new(replica.snapshot()))
        })
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_replace(
        replica: *mut Collaboration,
        base: *const Snapshot,
        start: usize,
        end: usize,
        data: *const u8,
        len: usize,
    ) -> *mut Vec<u8> {
        unsafe { replace_replica(replica, base, start, end, data, len, false) }
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_replace_joining_history(
        replica: *mut Collaboration,
        base: *const Snapshot,
        start: usize,
        end: usize,
        data: *const u8,
        len: usize,
    ) -> *mut Vec<u8> {
        unsafe { replace_replica(replica, base, start, end, data, len, true) }
    }

    unsafe fn replace_replica(
        replica: *mut Collaboration,
        base: *const Snapshot,
        start: usize,
        end: usize,
        data: *const u8,
        len: usize,
        join_previous: bool,
    ) -> *mut Vec<u8> {
        let result = (|| {
            let replica = unsafe { replica.as_mut() }?;
            let base = unsafe { base.as_ref() }?;
            let text = str::from_utf8(unsafe { input(data, len) }?).ok()?;
            let range = base.utf16_to_byte(start)?..base.utf16_to_byte(end)?;
            Some(
                replica
                    .replace_in_history_group(base, range, text, join_previous)
                    .ok()?
                    .update,
            )
        })();
        blob(result)
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_replace_utf16_many(
        replica: *mut Collaboration,
        base: *const Snapshot,
        data: *const u8,
        len: usize,
        count: usize,
    ) -> *mut Vec<u8> {
        let result = (|| {
            let replica = unsafe { replica.as_mut() }?;
            let base = unsafe { base.as_ref() }?;
            let edits = unsafe { super::packed_replacements(base, data, len, count) }?;
            replica.replace_many(base, &edits).ok()
        })();
        blob(result)
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_apply(
        replica: *mut Collaboration,
        data: *const u8,
        len: usize,
    ) -> i32 {
        let (Some(replica), Some(bytes)) =
            (unsafe { replica.as_mut() }, unsafe { input(data, len) })
        else {
            return -1;
        };
        match replica.apply(bytes) {
            Ok(changes) => i32::from(!changes.is_empty()),
            Err(_) => -1,
        }
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_apply_observed(
        replica: *mut Collaboration,
        data: *const u8,
        len: usize,
        context: *mut c_void,
        observe: Option<ReplicaObserver>,
    ) -> i32 {
        let (Some(replica), Some(bytes), Some(observe)) =
            (unsafe { replica.as_mut() }, unsafe { input(data, len) }, observe)
        else {
            return -1;
        };
        let Ok(changes) = replica.apply_mapped(bytes, |_, range, text| (range, text.to_owned())) else {
            return -1;
        };
        let changed = !changes.is_empty();
        report_changes(changes, context, observe);
        i32::from(changed)
    }

    #[cfg(all(test, not(target_family = "wasm")))]
    #[test]
    fn replica_history_tokens_refuse_null_and_report_actual_replay() {
        assert_eq!(unsafe { hick_editor_replica_history_token(ptr::null(), true) }, 0);
        assert_eq!(unsafe { hick_editor_replica_replayed_history_token(ptr::null()) }, 0);
        let mut author = Collaboration::with_client_id(41);
        author.enable_local_history();
        assert_eq!(unsafe { hick_editor_replica_history_token(&author, true) }, 0);
        author.replace(&author.snapshot(), 0..0, "🐝").unwrap();
        let id = unsafe { hick_editor_replica_history_token(&author, true) };
        assert_ne!(id, 0);
        let packet = unsafe { hick_editor_replica_replay_history(&mut author, true) };
        assert!(!packet.is_null());
        unsafe { hick_editor_blob_close(packet) };
        assert_eq!(unsafe { hick_editor_replica_replayed_history_token(&author) }, id);
        assert_eq!(unsafe { hick_editor_replica_history_token(&author, false) }, id);
    }

    #[cfg(all(test, not(target_family = "wasm")))]
    #[test]
    fn observed_replica_changes_rebuild_unicode_source_through_undo() {
        unsafe extern "C" fn append(context: *mut c_void, range: HickEditorRange, bytes: *const u8, len: usize) {
            let source = unsafe { &mut *context.cast::<Vec<u16>>() };
            let replacement = str::from_utf8(unsafe { slice::from_raw_parts(bytes, len) }).unwrap();
            source.splice(range.start..range.end, replacement.encode_utf16());
        }
        let seed = "a😀\r\nlast";
        let mut author = Collaboration::with_client_id(41);
        let mut reader = Collaboration::with_client_id(42);
        author.enable_local_history();
        let init = author.replace(&author.snapshot(), 0..0, seed).unwrap();
        reader.apply(&init.update).unwrap();
        let packet = author.replace_many(&author.snapshot(), &[(0..1, "A"), (7..11, "β")]).unwrap();
        let mut reader_text: Vec<u16> = seed.encode_utf16().collect();
        let context = (&mut reader_text as *mut Vec<u16>).cast();
        assert_eq!(unsafe {
            hick_editor_replica_apply_observed(&mut reader, packet.as_ptr(), packet.len(), context, Some(append))
        }, 1);
        assert_eq!(String::from_utf16(&reader_text).unwrap(), "A😀\r\nβ");
        assert_eq!(unsafe {
            hick_editor_replica_apply_observed(&mut reader, packet.as_ptr(), packet.len(), context, Some(append))
        }, 0);

        let mut author_text = reader_text.clone();
        let undo = unsafe {
            hick_editor_replica_replay_history_observed(&mut author, true,
                (&mut author_text as *mut Vec<u16>).cast(), Some(append))
        };
        assert!(!undo.is_null());
        let undo = unsafe { Box::from_raw(undo) };
        assert_eq!(String::from_utf16(&author_text).unwrap(), seed);
        assert_eq!(unsafe {
            hick_editor_replica_apply_observed(&mut reader, undo.as_ptr(), undo.len(), context, Some(append))
        }, 1);
        assert_eq!(reader_text, author_text);
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_vector(replica: *const Collaboration) -> *mut Vec<u8> {
        blob(unsafe { replica.as_ref() }.and_then(|replica| replica.state_vector().ok()))
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_diff(
        replica: *const Collaboration,
        vector: *const u8,
        len: usize,
    ) -> *mut Vec<u8> {
        blob(
            unsafe { replica.as_ref() }
                .and_then(|replica| replica.update_since(unsafe { input(vector, len) }?).ok()),
        )
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_history_confirmed(
        replica: *const Collaboration,
        data: *const u8,
        len: usize,
    ) -> bool {
        // SAFETY: both inputs are borrowed for the duration of the call.
        match (unsafe { replica.as_ref() }, unsafe { input(data, len) }) {
            (Some(replica), Some(update)) => replica.history_confirmed_by(update).unwrap_or(false),
            _ => false,
        }
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_anchor(
        replica: *const Collaboration,
        base: *const Snapshot,
        offset: usize,
        right: bool,
    ) -> *mut Vec<u8> {
        blob((|| {
            let replica = unsafe { replica.as_ref() }?;
            let base = unsafe { base.as_ref() }?;
            replica
                .anchor(
                    base,
                    base.utf16_to_byte(offset)?,
                    if right {
                        Affinity::Right
                    } else {
                        Affinity::Left
                    },
                )
                .ok()
        })())
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_replica_resolve(
        replica: *const Collaboration,
        data: *const u8,
        len: usize,
        offset: *mut usize,
    ) -> i32 {
        let result = (|| {
            let replica = unsafe { replica.as_ref() }?;
            let byte = replica
                .resolve_anchor(unsafe { input(data, len) }?)
                .ok()??;
            *unsafe { offset.as_mut() }? = replica.snapshot().byte_to_utf16(byte)?;
            Some(())
        })();
        i32::from(result.is_none())
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_blob_data(result: *const Vec<u8>) -> *const u8 {
        unsafe { result.as_ref() }.map_or(ptr::null(), |bytes| bytes.as_ptr())
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_blob_len(result: *const Vec<u8>) -> usize {
        unsafe { result.as_ref() }.map_or(0, Vec::len)
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_blob_close(result: *mut Vec<u8>) {
        if !result.is_null() {
            drop(unsafe { Box::from_raw(result) });
        }
    }
}
</host:copy>

## Link the same editor into each SwiftUI application

Import `HickoryRustEditor` from a macOS or iOS Swift package client. The module map
imports the same C header used by the other hosts. Build the Rust archive
for the client's target architecture and supply its directory as a linker
search path. SwiftPM compiles the Swift host once for the library, the
reference comparison and the rich fixture.

<host:copy id="editor-swift-package">
// swift-tools-version: 6.0
import PackageDescription
import Foundation

let collaboration: [SwiftSetting] = ProcessInfo.processInfo.environment["HICKORY_EDITOR_COLLABORATION"] == "1"
    ? [.define("HICKORY_EDITOR_COLLABORATION")] : []

let package = Package(
    name: "HickoryRustEditor",
    platforms: [.macOS(.v14), .iOS(.v17)],
    products: [
        .library(name: "HickoryRustEditor", targets: ["HickoryRustEditor"]),
        .executable(name: "compare", targets: ["AppKitComparison"]),
        .executable(name: "rich-preview", targets: ["RichPreview"]),
    ],
    targets: [
        .systemLibrary(name: "HickEditorABI", path: "include"),
        .target(name: "HickoryRustEditor", dependencies: ["HickEditorABI"], path: "apple", swiftSettings: collaboration),
        .executableTarget(
            name: "AppKitComparison", dependencies: ["HickoryRustEditor"],
            path: "examples", exclude: ["android", "gtk", "ios", "qt", "windows", "workloads.rs", "macos-rich.swift"],
            sources: ["macos-reference.swift"],
            swiftSettings: [.define("HICKORY_RUST_HOST")] + collaboration
        ),
        .executableTarget(
            name: "RichPreview", dependencies: ["HickoryRustEditor"],
            path: "examples", exclude: ["android", "gtk", "ios", "qt", "windows", "workloads.rs", "macos-reference.swift"],
            sources: ["macos-rich.swift"]
        ),
    ]
)
</host:copy>

<host:copy id="editor-swift-abi-module">
module HickEditorABI [system] {
    header "hick_editor.h"
    link "hick_editor"
    export *
}
</host:copy>

## Display and edit the visible rows

A host that has already reviewed several source replacements can submit one
revision-bound transaction. It supplies the final selection and owns the
undo record. For editor-owned history, capture only the replaced ranges
and derive the inverse offsets in source order. Undo of adjacent removals
can insert several pieces at the same offset in their original order.
A live replica publishes each batch in one update.
A host can consume an authored input event to prepare linked changes.
Marked text stays in the IME preview until its candidate is committed.
Programmatic replacements and history replay bypass this input callback.
Provider colors use a second indexed layer on the same native snapshot.
They follow authored ranges around the marked-text preview, while code
wrapping and rich layout continue to use the presentation geometry.

The SwiftUI representable mounts the scroll view. Swift owners free their C
handles when their lifetimes end. Looking up a row or copying its text uses
the same immutable snapshot so a viewport cannot accidentally mix revisions.
Borrow contiguous Swift UTF-8 for the synchronous C calls that open and edit
the rope. The workspace still needs an exact Swift string after each edit to
publish a draft and guard saves. Write the Rust snapshot directly into that
string's UTF-8 storage so publishing a large draft avoids allocating and
initializing an intermediate byte array.

<host:copy id="editor-swiftui-buffer">
import Foundation
import HickEditorABI
import SwiftUI
#if os(macOS)
import AppKit
import CoreText
#elseif os(iOS)
import UIKit
#endif

#if os(macOS)
/// Plain text host for the Rust buffer. The document view allocates layout for
/// the visible logical rows and leaves the full source in Rust.
public struct RustEditor: NSViewRepresentable {
    private let surface: RustEditorSurface

    public init(surface: RustEditorSurface) { self.surface = surface }

    public func makeNSView(context: Context) -> NSScrollView { surface.scroll }
    public func updateNSView(_ view: NSScrollView, context: Context) {}
}
#endif

public struct EditorReplacement: Sendable {
    let range: Range<Int>
    let text: String

    public init(range: Range<Int>, text: String) {
        self.range = range
        self.text = text
    }
}

public final class RustEditorDocument {
    private enum Storage {
        case plain(OpaquePointer)
        #if HICKORY_EDITOR_COLLABORATION
        case replica(RustEditorReplica)
        #endif
    }
    private var storage: Storage

    init?(_ text: String) {
        var text = text
        guard let handle = text.withUTF8({
            hick_editor_open($0.baseAddress, $0.count)
        }) else { return nil }
        storage = .plain(handle)
    }

    convenience init?(snapshot: RustEditorSnapshot) {
        self.init("")
        guard synchronize(snapshot, in: self.snapshot()) else { return nil }
    }

    #if HICKORY_EDITOR_COLLABORATION
    private var savedPreview: RustEditorSnapshot?

    fileprivate init(replica: RustEditorReplica, savedPreview: RustEditorSnapshot? = nil) {
        storage = .replica(replica)
        self.savedPreview = savedPreview
    }

    /// Keep the mounted document's exact snapshot while giving future edits
    /// to a fresh replica. The standalone handle has no remaining writer.
    fileprivate func stageSavedPreview(matching expected: RustEditorSnapshot) -> Bool {
        guard case .plain(let handle) = storage else { return false }
        let current = snapshot()
        guard current.matches(expected) else { return false }
        savedPreview = current
        storage = .replica(RustEditorReplica())
        hick_editor_close(handle)
        return true
    }

    fileprivate var hasSavedPreview: Bool { savedPreview != nil }

    fileprivate func admitSavedPreview() -> Bool {
        guard let savedPreview else { return true }
        guard let live = replica?.snapshot(), hick_editor_snapshot_equal(savedPreview.handle, live.handle) else { return false }
        self.savedPreview = nil
        return true
    }

    fileprivate var replica: RustEditorReplica? {
        if case .replica(let replica) = storage { return replica }
        return nil
    }
    #endif

    deinit { if case .plain(let handle) = storage { hick_editor_close(handle) } }

    public func snapshot() -> RustEditorSnapshot {
        // The document lives on the UI thread and owns a valid Rust handle.
        #if HICKORY_EDITOR_COLLABORATION
        if let savedPreview { return savedPreview }
        #endif
        switch storage {
        case .plain(let handle): return RustEditorSnapshot(hick_editor_snapshot(handle)!)
        #if HICKORY_EDITOR_COLLABORATION
        case .replica(let replica): return replica.snapshot()
        #endif
        }
    }

    func replace(_ range: Range<Int>, in snapshot: RustEditorSnapshot, with text: String) -> Data? {
        #if HICKORY_EDITOR_COLLABORATION
        if hasSavedPreview { return nil }
        #endif
        var text = text
        return text.withUTF8 { input in
            switch storage {
            case .plain(let handle):
                let result = hick_editor_replace(handle, snapshot.handle, range.lowerBound, range.upperBound, input.baseAddress, input.count)
                return result == HICK_EDITOR_OK ? Data() : nil
            #if HICKORY_EDITOR_COLLABORATION
            case .replica(let replica):
                return replica.replace(range, in: snapshot, bytes: input)
            #endif
            }
        }
    }

    fileprivate func replace(_ edits: [EditorReplacement], in snapshot: RustEditorSnapshot) -> Data? {
        #if HICKORY_EDITOR_COLLABORATION
        if hasSavedPreview { return nil }
        #endif
        var table = Data()
        var payload = Data()
        for edit in edits {
            guard let start = UInt32(exactly: edit.range.lowerBound),
                  let end = UInt32(exactly: edit.range.upperBound),
                  let offset = UInt32(exactly: payload.count),
                  let count = UInt32(exactly: edit.text.utf8.count) else { return nil }
            for value in [start, end, offset, count] {
                var little = value.littleEndian
                withUnsafeBytes(of: &little) { table.append(contentsOf: $0) }
            }
            payload.append(contentsOf: edit.text.utf8)
        }
        table.append(payload)
        return table.withUnsafeBytes { data in
            let input = data.bindMemory(to: UInt8.self)
            switch storage {
            case .plain(let handle):
                let result = hick_editor_replace_utf16_many(handle, snapshot.handle, input.baseAddress, input.count, edits.count)
                return result == HICK_EDITOR_OK ? Data() : nil
            #if HICKORY_EDITOR_COLLABORATION
            case .replica(let replica):
                return replica.replace(edits.count, in: snapshot, bytes: input)
            #endif
            }
        }
    }

    fileprivate func synchronize(_ text: String, in snapshot: RustEditorSnapshot) -> Bool {
        guard case .plain = storage else { return false }
        return replace(0..<snapshot.length, in: snapshot, with: text) != nil
    }

    fileprivate func synchronize(_ source: RustEditorSnapshot, in base: RustEditorSnapshot) -> Bool {
        guard case .plain(let handle) = storage else { return false }
        return hick_editor_restore(handle, base.handle, source.handle) == HICK_EDITOR_OK
    }
}

#if HICKORY_EDITOR_COLLABORATION
/// The host serializes access to a replica. A new document opens empty and joins the room's history.
public final class RustEditorReplica {
    private let handle: OpaquePointer
    public let clientID: UInt32
    fileprivate let usesLocalHistory: Bool

    public init(clientID: UInt32 = UInt32.random(in: 0...UInt32.max), localHistory: Bool = true) {
        self.clientID = clientID
        usesLocalHistory = localHistory
        handle = (localHistory ? hick_editor_replica_open_with_history(clientID) : hick_editor_replica_open(clientID))!
    }

    deinit { hick_editor_replica_close(handle) }

    fileprivate func snapshot() -> RustEditorSnapshot {
        RustEditorSnapshot(hick_editor_replica_snapshot(handle)!)
    }

    fileprivate func canReplayHistory(undo: Bool) -> Bool {
        hick_editor_replica_can_replay_history(handle, undo)
    }

    fileprivate func replayHistory(undo: Bool) -> Data? {
        copy(hick_editor_replica_replay_history(handle, undo))
    }

    public func stateVector() -> Data? { copy(hick_editor_replica_vector(handle)) }

    public func update(since vector: Data) -> Data? {
        vector.withUnsafeBytes { bytes in
            let input = bytes.bindMemory(to: UInt8.self)
            return copy(hick_editor_replica_diff(handle, input.baseAddress, input.count))
        }
    }

    fileprivate func replace(_ range: Range<Int>, in snapshot: RustEditorSnapshot,
                             bytes: UnsafeBufferPointer<UInt8>) -> Data? {
        copy(hick_editor_replica_replace(handle, snapshot.handle, range.lowerBound, range.upperBound, bytes.baseAddress, bytes.count))
    }

    fileprivate func replace(_ count: Int, in snapshot: RustEditorSnapshot,
                             bytes: UnsafeBufferPointer<UInt8>) -> Data? {
        copy(hick_editor_replica_replace_utf16_many(handle, snapshot.handle, bytes.baseAddress, bytes.count, count))
    }

    fileprivate func merge(_ update: Data) -> Int32 {
        update.withUnsafeBytes { bytes in
            let input = bytes.bindMemory(to: UInt8.self)
            return hick_editor_replica_apply(handle, input.baseAddress, input.count)
        }
    }

    public func relativePosition(in snapshot: RustEditorSnapshot, offset: Int, rightAffinity: Bool = true) -> Data? {
        guard offset >= 0 else { return nil }
        return copy(hick_editor_replica_anchor(handle, snapshot.handle, offset, rightAffinity))
    }

    public func resolve(_ position: Data) -> Int? {
        position.withUnsafeBytes { bytes in
            let input = bytes.bindMemory(to: UInt8.self)
            var offset = 0
            return hick_editor_replica_resolve(handle, input.baseAddress, input.count, &offset) == 0 ? offset : nil
        }
    }

    private func copy(_ blob: OpaquePointer?) -> Data? {
        guard let blob else { return nil }
        defer { hick_editor_blob_close(blob) }
        let length = hick_editor_blob_len(blob)
        if length == 0 { return Data() }
        guard let bytes = hick_editor_blob_data(blob) else { return nil }
        return Data(bytes: bytes, count: length)
    }
}
#endif

/// Rust stores an immutable Arc-backed rope. Reads hold this handle alive and
/// never mutate the document, so a worker may inspect a retained revision.
public final class RustEditorSnapshot: @unchecked Sendable {
    fileprivate let handle: OpaquePointer

    fileprivate init(_ handle: OpaquePointer) { self.handle = handle }
    deinit { hick_editor_release(handle) }

    /// Build the initial index on the calling thread and retain only its immutable snapshot.
    public static func prepare(text: String) -> RustEditorSnapshot? {
        RustEditorDocument(text)?.snapshot()
    }

    public var length: Int { hick_editor_utf16_length(handle) }
    public var lineCount: Int { hick_editor_line_count(handle) }

    /// True when both handles refer to the same native editing revision.
    public func matches(_ other: RustEditorSnapshot) -> Bool {
        hick_editor_snapshot_matches(handle, other.handle)
    }

    public func hasSameText(as other: RustEditorSnapshot) -> Bool {
        hick_editor_snapshot_equal(handle, other.handle)
    }

    public func matchesText(_ text: String) -> Bool {
        var utf8 = text
        return utf8.withUTF8 { hick_editor_snapshot_equal_bytes(handle, $0.baseAddress, $0.count) }
    }

    fileprivate func replacing(_ range: Range<Int>, with text: String) -> RustEditorSnapshot? {
        var text = text
        return text.withUTF8 { bytes in
            hick_editor_preview_replace(handle, range.lowerBound, range.upperBound, bytes.baseAddress, bytes.count)
                .map(RustEditorSnapshot.init)
        }
    }

    public func line(_ index: Int) -> Range<Int>? {
        var range = HickEditorRange()
        guard hick_editor_line_utf16(handle, index, &range) == HICK_EDITOR_OK else { return nil }
        return range.start..<range.end
    }

    public func line(at offset: Int) -> Int? {
        var line = 0
        guard hick_editor_line_at(handle, offset, &line) == HICK_EDITOR_OK else { return nil }
        return line
    }

    public func string(in range: Range<Int>) -> String? {
        var bytes = HickEditorRange()
        guard hick_editor_utf8_range(handle, range.lowerBound, range.upperBound, &bytes) == HICK_EDITOR_OK else {
            return nil
        }
        let count = bytes.end - bytes.start
        var succeeded = false
        let text = String(unsafeUninitializedCapacity: count) { output in
            succeeded = hick_editor_read_utf8(handle, bytes.start, bytes.end, output.baseAddress, output.count) == HICK_EDITOR_OK
            // Rust fills the entire range on success. Publish no bytes on failure.
            return succeeded ? count : 0
        }
        return succeeded ? text : nil
    }

    /// Report authored UTF-16 ranges without copying the window into Swift.
    public func visitLiteralMatches(_ literal: String, in range: Range<Int>, _ visit: (Range<Int>) -> Bool) -> Bool {
        guard range.lowerBound >= 0, range.upperBound <= length else { return false }
        var literal = literal
        return withoutActuallyEscaping(visit) { escaped in
            var callback = escaped
            return withUnsafeMutablePointer(to: &callback) { context in
                literal.withUTF8 { needle in
                    hick_editor_visit_literal_utf16(handle, range.lowerBound, range.upperBound, needle.baseAddress, needle.count,
                                                   context) { context, match in
                        guard let context else { return false }
                        return context.assumingMemoryBound(to: ((Range<Int>) -> Bool).self).pointee(match.start..<match.end)
                    } == HICK_EDITOR_OK
                }
            }
        }
    }

    func prefix(of range: Range<Int>, limit: Int) -> String {
        let end = min(range.lowerBound + limit, range.upperBound)
        // A cap in the middle of a surrogate pair rounds inward for display.
        return string(in: range.lowerBound..<end)
            ?? string(in: range.lowerBound..<max(range.lowerBound, end - 1))
            ?? ""
    }
}

</host:copy>

Resolve measured block positions in Rust and keep each native renderer with its
own source range. The view will ask for rows only within the paint clip. Inline
styles retain their source lengths and are looked up by the rendered text range.

The host can draw a block or mount a native subview for it. A subview is needed
only while its projected row intersects the viewport, and an obsolete source
revision immediately removes it. A stable view ID lets a same-revision geometry
update retain a mounted child across reflow. Inline style ranges can overlap when markup
nests. The running maximum end offset identifies the first possible overlap
without checking the entire document on every paint.
Prepare those offsets and validate source boundaries on a worker. Native
attributes stay on the main actor in a small palette. The prepared ranges carry
their snapshot, so attaching them to another revision fails even if its text
happens to have the same bytes.

For an inline view, shape the source first and mount the widget at that range.
Keep the source readable while measurement is pending. A measured view reserves
one Core Text run with the measured width. Drawing and hit testing share the
same mapping across the shortened display string. Selection over a projected
range restores the authored text without changing the document.

In paragraph mode the presenter supplies sorted source line ranges. Split
long paragraphs at authored endings into groups of up to 64 lines and 8,192
UTF-16 units. A physical line beyond the size limit keeps its existing large
line handling, and the prose that follows can form a new group. Store one
ordered range per group and find a line's group by binary search. Measure
groups near the viewport. Keep each measured group in a single layout block
so its logical lines resolve to shared row geometry.
Keep row fragments and measurement attempts only near the viewport. The
Rust layout keeps earlier block heights so the scroll position remains
stable when fragments are evicted. Recreate fragments from the current
revision when a region is visited again, and skip publishing a geometry
change when its measured height matches.
Measure an inline widget as an indivisible item and keep its measured
width for this revision when it scrolls offscreen. The source remains visible
until that measurement arrives. Apply the same ordered substitutions for soft
endings and widgets when shaping a row, so the caret, input method, selection,
and accessibility continue to use authored offsets.
With wrapping enabled, give an isolated prose line containing an inline widget
the same measurement path. It needs a measured layout block only if it spans
more than one visual row. Reconstruct offscreen fragments using the same
projection so geometry queries still account for the width of the widget.
For a longer authored line, keep the bounded horizontal window while a
detached Core Text pass measures wrapping. Admit one viewport batch against
the same source revision, width and presentation. Keep only the nearby
results. Oversized fragments use the horizontal window so drawing stays
bounded. Send inline attachment ranges and optional measured widths to the
worker. An unmeasured or revealed attachment reserves its literal source
width. Keep its range atomic and use the same source mapping when drawing.
While a matching markup update prepares replacement rows, show a bounded
window at the previous source anchor and return to that anchor when ready.
Shape very long lines in windows of at most 32,768 UTF-16 units. Keep full
visual rows and discard the last few provisional rows at each window edge.
The next window starts at an authored offset from those rows, helping the
balances near a window edge look like the nearby prose. Protect grapheme
and attachment boundaries and bound the total retained visual rows as well.
For code, use the break index from the whole line to pick window edges and
preserve lexical context and continuation indentation. If one literal or
comment spans the entire window, keep the bounded horizontal fallback.
When the rows arrive, preserve a caret that was visible in the fallback even
if a different authored line was at the top of the viewport.
Capture the immutable fonts from the style palette before starting that pass.
The worker applies font spans in source order, skips foreground-only spans,
and refuses attributes it cannot faithfully measure. Dense syntax colors
need no style scan on the UI thread to qualify for background wrapping.
Retain one recent whole-line measurement when a revision retires the
viewport cache. A worker can reuse it after comparing exact text, relative
font spans and attachment widths and ranges. Shift the resulting source
fragments when an earlier edit moved the line.
Prepare bounded prose groups from the immutable snapshot alongside styles.
Keep that index when attaching a presentation or changing a measured block's
height. Resolve occupancy when looking up a paragraph so attaching another
presentation does not have to copy every group on the main actor. If code or
a rich row overlaps any part of an authored paragraph, exclude every group
in that paragraph. Callers that supply overlapping or out-of-order ranges
retain their original first-admitted-range behavior.

At a local edit, the editor knows the exact changed offsets. Use them to carry
styles and attachments to the next revision before updating AppKit geometry.
Keep a whole-row attachment only when both relocated row boundaries still
line up. Its view identity carries the existing typesetter and measurement to
the new position. Host actions verify the current source independently.

A font change rebuilds the current presentation with new row and glyph
metrics. Capture the visible source offset and its displacement first.
The palette and attachment builders follow the same mounted view, while
the current document, selection and history stay with their existing owners.

<host:copy id="editor-swiftui-presentation">
// Rust only exposes shared borrows for window lookup and layout. The
// last Swift owner closes the immutable index after any worker using it returns.
private final class LongCodeWrapIndex: @unchecked Sendable {
    let handle: OpaquePointer

    init?(_ text: String) {
        var text = text
        guard let handle = text.withUTF8({ hick_editor_code_wrap_index_open($0.baseAddress, $0.count) }) else { return nil }
        self.handle = handle
    }

    init?(source: RustEditorSnapshot, range: Range<Int>) {
        guard let handle = hick_editor_code_wrap_index_snapshot(source.handle, range.lowerBound, range.upperBound)
        else { return nil }
        self.handle = handle
    }

    deinit { hick_editor_code_wrap_index_close(handle) }
}


#if os(macOS)
public struct EditorBlock {
    let lines: Range<Int>
    let height: CGFloat
    let draw: ((NSRect) -> Void)?
    let makeView: (@MainActor () -> NSView)?
    let viewID: String?

    public init(lines: Range<Int>, height: CGFloat, draw: @escaping (NSRect) -> Void) {
        self.lines = lines
        self.height = height
        self.draw = draw
        makeView = nil
        viewID = nil
    }

    public init(lines: Range<Int>, height: CGFloat, viewID: String, makeView: @escaping @MainActor () -> NSView) {
        self.lines = lines
        self.height = height
        draw = nil
        self.makeView = makeView
        self.viewID = viewID
    }
}

public struct EditorSpan {
    let range: Range<Int>
    let attributes: [NSAttributedString.Key: Any]

    public init(range: Range<Int>, attributes: [NSAttributedString.Key: Any]) {
        self.range = range
        self.attributes = attributes
    }
}
#endif

/// Ordered style spans validated against one immutable source revision.
/// Workers can prepare ranges without constructing native text attributes.
public struct EditorStyleIndex: Sendable {
    public struct Span: Sendable {
        public let range: Range<Int>
        let paletteIndex: Int

        public init(range: Range<Int>, paletteIndex: Int) {
            self.range = range
            self.paletteIndex = paletteIndex
        }
    }

    fileprivate let source: RustEditorSnapshot
    fileprivate let spans: [Span]
    fileprivate let ends: [Int]
    fileprivate let lastPaletteIndex: Int

    public init?(source: RustEditorSnapshot, spans: [Span]) {
        var previousStart = 0, farthestEnd = 0, lastPaletteIndex = -1
        var ends: [Int] = []
        ends.reserveCapacity(spans.count)
        for span in spans {
            guard !Task.isCancelled, span.range.lowerBound >= previousStart, !span.range.isEmpty,
                  span.paletteIndex >= 0, source.line(at: span.range.lowerBound) != nil,
                  source.line(at: span.range.upperBound) != nil else { return nil }
            previousStart = span.range.lowerBound
            farthestEnd = max(farthestEnd, span.range.upperBound)
            lastPaletteIndex = max(lastPaletteIndex, span.paletteIndex)
            ends.append(farthestEnd)
        }
        self.source = source
        self.spans = spans
        self.ends = ends
        self.lastPaletteIndex = lastPaletteIndex
    }

    public func retaining(in source: RustEditorSnapshot, map: (Range<Int>) -> Range<Int>?) -> EditorStyleIndex? {
        EditorStyleIndex(source: source, spans: spans.compactMap { span in
            map(span.range).map { Span(range: $0, paletteIndex: span.paletteIndex) }
        })
    }

    fileprivate func firstStyle(endingAfter offset: Int) -> Int {
        var left = 0
        var right = spans.count
        while left < right {
            let mid = left + (right - left) / 2
            if ends[mid] <= offset {
                left = mid + 1
            } else {
                right = mid
            }
        }
        return left
    }

    fileprivate func visitStyles(start sourceStart: Int, length: Int, destination: Int,
                                 _ visit: (Int, NSRange) throws -> Void) rethrows {
        let sourceEnd = sourceStart + length
        for index in firstStyle(endingAfter: sourceStart)..<spans.count {
            let span = spans[index]
            guard span.range.lowerBound < sourceEnd else { break }
            let start = max(span.range.lowerBound, sourceStart)
            let end = min(span.range.upperBound, sourceEnd)
            if start < end {
                try visit(span.paletteIndex, NSRange(location: destination + start - sourceStart, length: end - start))
            }
        }
    }
}

#if os(macOS)
public struct EditorInlineView {
    let line: Int
    let range: Range<Int>
    let id: String
    let makeView: @MainActor (@escaping @MainActor (CGSize) -> Void) -> NSView

    public init(line: Int, range: Range<Int>, id: String,
                makeView: @escaping @MainActor (@escaping @MainActor (CGSize) -> Void) -> NSView) {
        self.line = line
        self.range = range
        self.id = id
        self.makeView = makeView
    }
}

private struct ShapedEditorLine {
    let line: CTLine
    let xOrigin: CGFloat
    let sourceStart: Int
    let sourceLength: Int
    let replacements: [(source: Range<Int>, display: Int)]
    let inlineFrames: [(view: EditorInlineView, rect: NSRect)]

    func displayOffset(_ source: Int) -> Int {
        var removed = 0
        for item in replacements {
            if source < item.source.upperBound { return min(source - removed, item.display) }
            removed += item.source.count - 1
        }
        return source - removed
    }

    func sourceOffset(_ display: Int) -> Int {
        Self.sourceOffset(display, start: sourceStart, replacements: replacements)
    }

    static func sourceOffset(_ display: Int, start: Int,
                             replacements: [(source: Range<Int>, display: Int)]) -> Int {
        var removed = 0
        for item in replacements where item.display < display { removed += item.source.count - 1 }
        return start + display + removed
    }
}

private final class WrapMeasurements {
    let text: String
    let projection: ShapedEditorLine
    let width: CGFloat
    let inlineWidths: [CGFloat?]
    var geometry: WrapGeometry?

    init(text: String, projection: ShapedEditorLine, inlineWidths: [CGFloat?] = []) {
        self.text = text
        self.projection = projection
        self.inlineWidths = inlineWidths
        width = CTLineGetTypographicBounds(projection.line, nil, nil, nil)
    }

    var sourceUnits: Int { max(1, projection.sourceLength) }
}

// Store offsets and advances without retaining the shaped line or its native views.
private final class WrapGeometry: Sendable {
    struct Point: Sendable {
        let offset: Int32
        let width: UInt32
    }

    let bytes: [UInt8]
    private let prefix: [Point]
    let sourceStart: Int
    let replacements: [(source: Range<Int>, display: Int)]

    init(bytes: [UInt8], prefix: [Point], projection: ShapedEditorLine) {
        self.bytes = bytes
        self.prefix = prefix
        sourceStart = projection.sourceStart
        replacements = projection.replacements
    }

    func point(at byte: Int) -> Point? {
        guard byte >= 0, byte < prefix.count else { return nil }
        let point = prefix[byte]
        return point.offset >= 0 ? point : nil
    }

    func sourceOffset(_ display: Int) -> Int {
        ShapedEditorLine.sourceOffset(display, start: sourceStart, replacements: replacements)
    }
}

private enum WrapMeasurementKey: Hashable {
    case line(Int)
    case paragraph(Int)
}

private struct WrappedFragment: Sendable {
    let source: Range<Int>
    let indent: CGFloat

    static func index(at offset: Int, in rows: [Self], preferred: Int? = nil) -> Int? {
        if let preferred, rows.indices.contains(preferred) {
            let range = rows[preferred].source
            let end = preferred + 1 < rows.count ? rows[preferred + 1].source.lowerBound : range.upperBound
            if range.lowerBound <= offset && offset <= end { return preferred }
        }
        var lower = 0, upper = rows.count
        while lower < upper {
            let middle = lower + (upper - lower) / 2
            if rows[middle].source.lowerBound <= offset { lower = middle + 1 }
            else { upper = middle }
        }
        return lower == 0 ? nil : lower - 1
    }
}

private struct LongWrapInput: Sendable, Equatable {
    struct Attachment: Sendable, Equatable {
        let source: Range<Int>
        let width: CGFloat?
    }

    let line: Int
    let range: Range<Int>
    let code: Bool
    let attachments: [Attachment]
}

private struct LongWrapResult: Sendable {
    let request: UUID
    let input: LongWrapInput
    let fragments: [WrappedFragment]
}

private typealias MeasuredLongWrap = (row: LongWrapResult, measurement: LongWrapMeasurement?, codeIndex: LongCodeWrapIndex?)

private struct LongWrapMeasurement: Sendable {
    let input: LongWrapInput
    let text: String
    let fonts: [EditorWrapStyles.FontRun]
    let geometry: WrapGeometry
    let endingBytes: Int

    func matches(_ next: LongWrapInput, text newText: String, fonts newFonts: [EditorWrapStyles.FontRun]) -> Bool {
        guard input.code == next.code, input.range.count == next.range.count,
              input.attachments.count == next.attachments.count, fonts == newFonts,
              text.utf8.elementsEqual(newText.utf8) else { return false }
        let shift = next.range.lowerBound - input.range.lowerBound
        return zip(input.attachments, next.attachments).allSatisfy { previous, current in
            previous.width == current.width &&
                previous.source.lowerBound + shift == current.source.lowerBound &&
                previous.source.upperBound + shift == current.source.upperBound
        }
    }
}

private struct CodeWrapWindow {
    let index: LongCodeWrapIndex
    let range: Range<Int>
    let indent: UInt32?
    var endingBytes: Int = 0
}

private struct WrapMeasureContext {
    let geometry: WrapGeometry
    let endingBytes: Int

    func point(at byte: Int) -> WrapGeometry.Point? {
        let displayed = geometry.bytes.count
        guard byte <= displayed + endingBytes else { return nil }
        return geometry.point(at: min(displayed, byte))
    }
}

private struct CodeWrapScope: Sendable {
    let index: LongCodeWrapIndex
    let start: Int

    func window(_ source: Range<Int>, endingBytes: Int) -> CodeWrapWindow {
        let range = (source.lowerBound - start)..<(source.upperBound - start)
        return CodeWrapWindow(index: index, range: range, indent: nil, endingBytes: endingBytes)
    }
}

private struct CodeWrapRegion: Sendable, Equatable {
    static let immediateUnitLimit = 262_144
    let lines: Range<Int>
    let source: Range<Int>
}

private actor LargeCodeScopeWorker {
    func index(_ region: CodeWrapRegion, source: RustEditorSnapshot) -> CodeWrapScope? {
        guard !Task.isCancelled else { return nil }
        return LongCodeWrapIndex(source: source, range: region.source).map {
            CodeWrapScope(index: $0, start: region.source.lowerBound)
        }
    }
}

private final class WrappedLayout {
    let handle: OpaquePointer
    init(_ handle: OpaquePointer) { self.handle = handle }
    deinit { hick_editor_layout_close(handle) }

    func row(line: Int) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_layout_row_for_line(handle, line, &row) == 1 ? row : nil
    }

    func row(y: UInt64) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_layout_row_at(handle, y, &row) == 1 ? row : nil
    }
}

private final class MeasuredWrapLayout {
    private let handle: OpaquePointer
    private(set) var revision: UInt64 = 0

    init?(source: RustEditorSnapshot, lineHeight: UInt64) {
        guard let handle = hick_editor_live_layout_open(source.handle, lineHeight) else { return nil }
        self.handle = handle
    }

    deinit { hick_editor_live_layout_close(handle) }

    func matches(_ source: RustEditorSnapshot) -> Bool { hick_editor_live_layout_matches(handle, source.handle) == 1 }
    var height: UInt64 { hick_editor_live_layout_height(handle) }

    func set(_ lines: Range<Int>, height: UInt64) -> Bool {
        guard hick_editor_live_layout_set(handle, lines.lowerBound, lines.upperBound, height) == 1 else { return false }
        revision &+= 1
        return true
    }

    func remove(_ line: Int) -> Bool {
        guard hick_editor_live_layout_remove(handle, line) == 1 else { return false }
        revision &+= 1
        return true
    }

    func row(line: Int) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_live_layout_row_for_line(handle, line, &row) == 1 ? row : nil
    }

    func row(y: UInt64) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_live_layout_row_at(handle, y, &row) == 1 ? row : nil
    }
}

private func literalInlineWidth(_ text: NSAttributedString, range: NSRange) -> CGFloat {
    let literal = text.attributedSubstring(from: range)
    return max(1, CTLineGetTypographicBounds(CTLineCreateWithAttributedString(literal), nil, nil, nil))
}

private func inlineRun(width: CGFloat) -> CTRunDelegate? {
    let value = Unmanaged.passRetained(NSNumber(value: Double(width)))
    var callbacks = CTRunDelegateCallbacks(version: kCTRunDelegateCurrentVersion,
        dealloc: { Unmanaged<NSNumber>.fromOpaque($0).release() },
        getAscent: { _ in 0 }, getDescent: { _ in 0 },
        getWidth: { CGFloat(Unmanaged<NSNumber>.fromOpaque($0).takeUnretainedValue().doubleValue) })
    if let run = CTRunDelegateCreate(&callbacks, value.toOpaque()) { return run }
    value.release()
    return nil
}

/// The parser supplies whole authored line groups and the prefix to hide
/// after each soft break. An empty prefix still projects the line ending.
public struct EditorMarkdownProse: Sendable {
    public let paragraphs: [Range<Int>]
    public let prefixes: [Int: Int]

    public init(_ source: String) {
        var source = source
        let result = source.withUTF8 { hick_editor_markdown_prose($0.baseAddress, $0.count) }
        defer { if let result { hick_editor_markdown_tables_close(result) } }
        var length = 0
        let pairs: [[Int]]
        if let result, let bytes = hick_editor_markdown_tables_data(result, &length) {
            pairs = (try? JSONDecoder().decode([[Int]].self, from: Data(bytes: bytes, count: length))) ?? []
        } else {
            pairs = []
        }
        var paragraphs: [Range<Int>] = []
        var prefixes: [Int: Int] = [:]
        for pair in pairs where pair.count == 2 {
            let line = pair[0]
            prefixes[line] = pair[1]
            if let last = paragraphs.last, last.upperBound == line {
                paragraphs[paragraphs.count - 1] = last.lowerBound..<(line + 1)
            } else {
                paragraphs.append((line - 1)..<(line + 1))
            }
        }
        self.paragraphs = paragraphs
        self.prefixes = prefixes
    }
}

public struct EditorProseIndex: Sendable {
    fileprivate static let wrapUnitLimit = 8192
    private static let paragraphLineLimit = 64
    fileprivate let source: RustEditorSnapshot
    fileprivate let paragraphs: [(authored: Range<Int>, groups: Range<Int>)]
    private let groups: [Range<Int>]
    fileprivate let ordered: Bool
    fileprivate let prefixes: [Int: Int]

    public init?(source: RustEditorSnapshot, paragraphs: [Range<Int>], prefixes: [Int: Int] = [:]) {
        var entries: [(Range<Int>, Range<Int>)] = []
        var groups: [Range<Int>] = []
        var ordered = true
        var previousEnd = 0
        for lines in paragraphs {
            guard !Task.isCancelled else { return nil }
            guard lines.lowerBound >= 0, lines.upperBound <= source.lineCount, lines.count > 1 else { continue }
            ordered = ordered && lines.lowerBound >= previousEnd
            previousEnd = lines.upperBound
            let first = groups.count
            var start = lines.lowerBound
            while start < lines.upperBound - 1 {
                guard !Task.isCancelled else { return nil }
                let end = Self.paragraphGroupEnd(start: start, limit: lines.upperBound, source: source)
                if end - start > 1 { groups.append(start..<end) }
                start = end
            }
            entries.append((lines, first..<groups.count))
        }
        self.source = source
        self.paragraphs = entries
        self.groups = groups
        self.ordered = ordered
        self.prefixes = prefixes
    }

    fileprivate func group(at line: Int, excluding occupied: IndexSet) -> Range<Int>? {
        var lower = 0
        var upper = paragraphs.count
        while lower < upper {
            let middle = lower + (upper - lower) / 2
            let paragraph = paragraphs[middle]
            if line < paragraph.authored.lowerBound { upper = middle }
            else if line >= paragraph.authored.upperBound { lower = middle + 1 }
            else {
                guard !occupied.intersects(integersIn: paragraph.authored) else { return nil }
                return Self.group(at: line, in: groups[paragraph.groups])
            }
        }
        return nil
    }

    fileprivate static func group(at line: Int, in groups: ArraySlice<Range<Int>>) -> Range<Int>? {
        var lower = groups.startIndex
        var upper = groups.endIndex
        while lower < upper {
            let middle = lower + (upper - lower) / 2
            let group = groups[middle]
            if line < group.lowerBound { upper = middle }
            else if line >= group.upperBound { lower = middle + 1 }
            else { return group }
        }
        return nil
    }

    fileprivate func admittedGroups(excluding occupied: IndexSet) -> [Range<Int>] {
        var available: [Range<Int>] = []
        var previousEnd = 0
        for paragraph in paragraphs {
            let lines = paragraph.authored
            guard lines.lowerBound >= previousEnd, !occupied.intersects(integersIn: lines) else { continue }
            available.append(contentsOf: groups[paragraph.groups])
            previousEnd = lines.upperBound
        }
        return available
    }

    private static func paragraphGroupEnd(start: Int, limit: Int, source: RustEditorSnapshot) -> Int {
        let first = start + 1
        guard let offset = source.line(start)?.lowerBound else { return first }
        var upper = start + min(paragraphLineLimit, limit - start)
        if let last = source.line(upper - 1), last.upperBound - offset <= wrapUnitLimit { return upper }
        upper -= 1
        var lower = first
        while lower < upper {
            let end = lower + (upper - lower + 1) / 2
            if let last = source.line(end - 1), last.upperBound - offset <= wrapUnitLimit {
                lower = end
            } else {
                upper = end - 1
            }
        }
        return lower
    }
}

// The only reference in this palette is an immutable Core Text font. Keep
// AppKit views, colors and other attributes in the presentation on the UI thread.
private enum EditorWrapStyle: @unchecked Sendable {
    case inherited
    case font(CTFont)
    case unsupported

    init(_ attributes: [NSAttributedString.Key: Any]) {
        if attributes.keys.contains(where: { $0 != .foregroundColor && $0 != .font }) {
            self = .unsupported
        } else if let font = attributes[.font] as? NSFont {
            self = .font(font as CTFont)
        } else {
            self = attributes[.font] == nil ? .inherited : .unsupported
        }
    }

    var affectsGeometry: Bool {
        if case .inherited = self { return false }
        return true
    }
}

private struct EditorWrapStyles: Sendable {
    private enum Measurement: Error { case unsupported }
    // The Core Text font is immutable, like the font in EditorWrapStyle.
    struct FontRun: @unchecked Sendable, Equatable {
        let font: CTFont
        let range: NSRange

        static func == (lhs: Self, rhs: Self) -> Bool {
            lhs.range == rhs.range && CFEqual(lhs.font, rhs.font)
        }
    }
    let index: EditorStyleIndex
    let palette: [EditorWrapStyle]
    let affectsGeometry: Bool

    init(index: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]]) {
        self.index = index
        self.palette = palette.map(EditorWrapStyle.init)
        affectsGeometry = self.palette.contains(where: \.affectsGeometry)
    }

    func apply(to text: NSMutableAttributedString, start: Int) throws {
        try visitFonts(start: start, length: text.length) { font, range in
            text.addAttribute(.font, value: font, range: range)
        }
    }

    func fontRuns(start: Int, length: Int) throws -> [FontRun] {
        var runs: [FontRun] = []
        try visitFonts(start: start, length: length) { font, range in
            runs.append(FontRun(font: font, range: range))
        }
        return runs
    }

    private func visitFonts(start: Int, length: Int, _ visit: (CTFont, NSRange) -> Void) throws {
        guard affectsGeometry else { return }
        try index.visitStyles(start: start, length: length, destination: 0) { entry, range in
            try Task.checkCancellation()
            switch palette[entry] {
            case .inherited: break
            case .font(let font): visit(font, range)
            case .unsupported: throw Measurement.unsupported
            }
        }
    }
}

private final class EditorPresentation {
    private let handle: OpaquePointer
    private static let scale: CGFloat = 64
    let blocks: [EditorBlock]
    let inlineViews: [Int: [EditorInlineView]]
    let inlineIDs: Set<String>
    let codeLines: IndexSet
    private var recentCodeRegion: CodeWrapRegion?
    private var recentCodeScope: (region: CodeWrapRegion, scope: CodeWrapScope?)?
    fileprivate let proseIndex: EditorProseIndex
    private let occupied: IndexSet
    private let fallbackParagraphGroups: [Range<Int>]?
    private let paragraphInlineLines: Set<Int>
    var paragraphIndexEntryCount: Int {
        let groups = fallbackParagraphGroups ?? proseIndex.admittedGroups(excluding: occupied)
        return groups.count + paragraphInlineLines.count(where: { EditorProseIndex.group(at: $0, in: groups[...]) == nil })
    }
    let paragraphInlineIDs: Set<String>
    private let styles: EditorStyleIndex
    private let palette: [[NSAttributedString.Key: Any]]
    let wrapStyles: EditorWrapStyles

    func restyled(rowHeight: CGFloat, palette: [[NSAttributedString.Key: Any]]) -> EditorPresentation? {
        EditorPresentation(rowHeight: rowHeight, blocks: blocks, styles: styles, palette: palette,
                           inlineViews: inlineViews.values.flatMap { $0 }.sorted { $0.range.lowerBound < $1.range.lowerBound },
                           codeLines: codeLines, proseIndex: proseIndex)
    }

    init?(
        rowHeight: CGFloat, blocks: [EditorBlock], styles: EditorStyleIndex,
        palette: [[NSAttributedString.Key: Any]], inlineViews: [EditorInlineView], codeLines: IndexSet,
        proseIndex: EditorProseIndex
    ) {
        guard let units = Self.units(rowHeight), units > 0, styles.lastPaletteIndex < palette.count else { return nil }
        let source = styles.source
        var measured: [HickEditorBlock] = []
        var viewIDs = Set<String>()
        for block in blocks {
            guard block.lines.lowerBound >= 0, let height = Self.units(block.height), height > 0 else {
                return nil
            }
            if let id = block.viewID, !viewIDs.insert(id).inserted { return nil }
            measured.append(HickEditorBlock(first_line: block.lines.lowerBound,
                                           end_line: block.lines.upperBound, height: height))
        }
        var inlineIDs = Set<String>(), lastEnd = 0
        for view in inlineViews {
            guard view.range.lowerBound >= lastEnd, !view.range.isEmpty, viewIDs.insert(view.id).inserted,
                  let line = source.line(view.line), line.lowerBound <= view.range.lowerBound,
                  view.range.upperBound <= line.upperBound,
                  source.line(at: view.range.lowerBound) != nil, source.line(at: view.range.upperBound) != nil else { return nil }
            lastEnd = view.range.upperBound
            inlineIDs.insert(view.id)
        }
        guard let opened = measured.withUnsafeBufferPointer({
            hick_editor_layout_open(source.handle, units, $0.baseAddress, $0.count)
        }) else { return nil }
        handle = opened
        self.blocks = blocks
        self.styles = styles
        self.palette = palette
        wrapStyles = EditorWrapStyles(index: styles, palette: palette)
        self.inlineViews = Dictionary(grouping: inlineViews, by: \.line)
        self.inlineIDs = inlineIDs
        self.codeLines = codeLines
        // Rich rows and code retain their independent geometry.
        var occupied = codeLines
        for block in blocks { occupied.insert(integersIn: block.lines) }
        let fallbackGroups = proseIndex.ordered ? nil : proseIndex.admittedGroups(excluding: occupied)
        self.proseIndex = proseIndex
        self.occupied = occupied
        fallbackParagraphGroups = fallbackGroups
        // An inline widget needs the same projection on an isolated line.
        // Its measured width determines breaks and its source range stays atomic.
        var inlineLines = Set<Int>()
        var paragraphInlineIDs = Set<String>()
        for view in inlineViews {
            guard !occupied.contains(view.line) else { continue }
            inlineLines.insert(view.line)
            paragraphInlineIDs.insert(view.id)
        }
        self.paragraphInlineLines = inlineLines
        self.paragraphInlineIDs = paragraphInlineIDs
    }

    func paragraph(at line: Int) -> Range<Int>? {
        let group = if let fallbackParagraphGroups {
            EditorProseIndex.group(at: line, in: fallbackParagraphGroups[...])
        } else {
            proseIndex.group(at: line, excluding: occupied)
        }
        return group ?? (paragraphInlineLines.contains(line) ? line..<(line + 1) : nil)
    }

    deinit { hick_editor_layout_close(handle) }

    var height: CGFloat { Self.points(hick_editor_layout_height(handle)) }

    func matches(_ source: RustEditorSnapshot) -> Bool {
        hick_editor_layout_matches(handle, source.handle) == 1
    }

    // The editor has the committed ranges before the parser sees the new
    // revision. Retain only spans with unchanged bytes and whole-row bounds.
    func rebased(after edits: [EditorReplacement], onto source: RustEditorSnapshot,
                 rowHeight: CGFloat, selection: NSRange,
                 visibleProse: [Range<Int>] = [], visiblePrefixes: [Int: Int] = [:]) -> EditorPresentation? {
        func map(_ range: Range<Int>) -> Range<Int>? {
            var delta = 0
            for edit in edits {
                if range.upperBound <= edit.range.lowerBound { break }
                guard range.lowerBound >= edit.range.upperBound else { return nil }
                delta += edit.text.utf16.count - edit.range.count
            }
            return (range.lowerBound + delta)..<(range.upperBound + delta)
        }
        func rows(_ lines: Range<Int>) -> Range<Int>? {
            guard let first = styles.source.line(lines.lowerBound),
                  let last = styles.source.line(lines.upperBound - 1),
                  let range = map(first.lowerBound..<last.upperBound),
                  let start = source.line(at: range.lowerBound),
                  let end = source.line(at: max(range.lowerBound, range.upperBound - 1)),
                  source.line(start)?.lowerBound == range.lowerBound,
                  source.line(end)?.upperBound == range.upperBound else { return nil }
            return start..<(end + 1)
        }

        let blocks = blocks.compactMap { block -> EditorBlock? in
            guard let lines = rows(block.lines),
                  let start = source.line(at: selection.location),
                  let end = source.line(at: NSMaxRange(selection)),
                  !lines.overlaps(start..<(end + 1)) else { return nil }
            if let id = block.viewID, let makeView = block.makeView {
                return EditorBlock(lines: lines, height: block.height, viewID: id, makeView: makeView)
            }
            return block.draw.map { EditorBlock(lines: lines, height: block.height, draw: $0) }
        }
        let inline = inlineViews.values.flatMap { $0 }.compactMap { view -> EditorInlineView? in
            guard let range = map(view.range), let line = source.line(at: range.lowerBound) else { return nil }
            return EditorInlineView(line: line, range: range, id: view.id, makeView: view.makeView)
        }.sorted { $0.range.lowerBound < $1.range.lowerBound }
        var code = IndexSet()
        for line in codeLines { if let mapped = rows(line..<(line + 1)) { code.insert(integersIn: mapped) } }
        let paragraphs = Array(Set(proseIndex.paragraphs.compactMap { rows($0.authored) } + visibleProse))
            .sorted { $0.lowerBound < $1.lowerBound }
        var prefixes: [Int: Int] = [:]
        for (line, length) in proseIndex.prefixes where length > 0 {
            if let mapped = rows(line..<(line + 1)) { prefixes[mapped.lowerBound] = length }
        }
        prefixes.merge(visiblePrefixes) { _, fresh in fresh }
        guard let styles = styles.retaining(in: source, map: map),
              let prose = EditorProseIndex(source: source, paragraphs: paragraphs, prefixes: prefixes) else { return nil }
        return EditorPresentation(rowHeight: rowHeight, blocks: blocks, styles: styles, palette: palette,
                                  inlineViews: inline, codeLines: code, proseIndex: prose)
    }

    func codeWrapRegion(at line: Int, source: RustEditorSnapshot) -> CodeWrapRegion? {
        guard codeLines.contains(line), matches(source) else { return nil }
        if let recentCodeRegion, recentCodeRegion.lines.contains(line) { return recentCodeRegion }
        guard let lines = codeLines.rangeView.first(where: { $0.upperBound > line }) else { return nil }
        let last = min(source.lineCount, lines.upperBound) - 1
        guard let start = source.line(lines.lowerBound)?.lowerBound, let end = source.line(last)?.upperBound
        else { return nil }
        let region = CodeWrapRegion(lines: lines, source: start..<end)
        recentCodeRegion = region
        return region
    }

    func immediateCodeScope(_ region: CodeWrapRegion, source: RustEditorSnapshot) -> CodeWrapScope? {
        if recentCodeScope?.region == region { return recentCodeScope?.scope }
        let scope = LongCodeWrapIndex(source: source, range: region.source).map {
            CodeWrapScope(index: $0, start: region.source.lowerBound)
        }
        recentCodeScope = (region, scope)
        return scope
    }

    func row(forLine line: Int) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_layout_row_for_line(handle, line, &row) == 1 ? row : nil
    }

    func row(at y: CGFloat) -> HickEditorLayoutRow? {
        guard let units = Self.units(y) else { return nil }
        var row = HickEditorLayoutRow()
        return hick_editor_layout_row_at(handle, units, &row) == 1 ? row : nil
    }

    func visitRows(in paint: NSRect, _ visit: (HickEditorLayoutRow, CGFloat, CGFloat) -> Void) {
        guard var y = Self.units(max(0, paint.minY)), paint.minY < height else { return }
        var row = HickEditorLayoutRow()
        while Self.points(y) < paint.maxY,
              hick_editor_layout_row_at(handle, y, &row) == 1 {
            visit(row, Self.points(row.top), Self.points(row.height))
            y = row.top + row.height
        }
    }

    func style(_ text: NSMutableAttributedString, sourceStart: Int, length: Int? = nil, destination: Int = 0) {
        styles.visitStyles(start: sourceStart, length: length ?? text.length, destination: destination) {
            text.addAttributes(palette[$0], range: $1)
        }
    }

    func changesGlyphGeometry(_ range: Range<Int>, line: Int) -> Bool {
        if inlineViews[line] != nil { return true }
        guard wrapStyles.affectsGeometry else { return false }
        let first = styles.firstStyle(endingAfter: range.lowerBound)
        for index in first..<styles.spans.count {
            let span = styles.spans[index]
            if span.range.lowerBound >= range.upperBound { break }
            if index - first == 128 { return true }
            if span.range.upperBound > range.lowerBound, wrapStyles.palette[span.paletteIndex].affectsGeometry { return true }
        }
        return false
    }

    static func points(_ units: UInt64) -> CGFloat { CGFloat(units) / scale }

    static func units(_ points: CGFloat) -> UInt64? {
        let value = points * scale
        guard value >= 0, value < CGFloat(UInt64.max) else { return nil }
        return UInt64(value)
    }
}

</host:copy>

Native scrolling needs the height of the whole document. Compute that from the
logical row count and AppKit font metrics. The scroll view can then move across
a large document without allocating a view or shaped line for every row. On installation, preserve the source
line and offset at the top of a scrolled viewport.

The opt-in wrap profile measures the visible authored lines and a small margin.
Store continuation heights as sparse entries in the existing vertical index.
Unvisited lines retain an estimated single row, and replacing the estimates
keeps the first visible source line anchored. Debugger and gutter callers see
one record per logical line. Drawing and pointer input use the continuation's
source range. Rich blocks retain their original geometry, and lines with
inline widgets keep their inline layout until widget widths can participate in
the wrap profile.

<host:copy id="editor-swiftui-geometry">
@MainActor
public final class RustEditorSurface {
    public let editor: RustEditorView
    public let scroll = NSScrollView()

    public convenience init?(text: String, font: NSFont, minimumLineHeight: CGFloat = 0) {
        guard let document = RustEditorDocument(text) else { return nil }
        self.init(document: document, font: font, minimumLineHeight: minimumLineHeight)
    }

    /// Mount an independently editable view sharing the saved rope nodes.
    public convenience init?(snapshot: RustEditorSnapshot, font: NSFont, minimumLineHeight: CGFloat = 0) {
        guard let document = RustEditorDocument(snapshot: snapshot) else { return nil }
        self.init(document: document, font: font, minimumLineHeight: minimumLineHeight)
    }

    #if HICKORY_EDITOR_COLLABORATION
    public convenience init(replica: RustEditorReplica, font: NSFont) {
        self.init(document: RustEditorDocument(replica: replica), font: font)
    }

    /// Display the saved text immediately without giving it a CRDT identity.
    public convenience init?(replica: RustEditorReplica, savedPreview: String, font: NSFont) {
        guard let source = RustEditorDocument(savedPreview)?.snapshot() else { return nil }
        self.init(document: RustEditorDocument(replica: replica, savedPreview: source), font: font)
        editor.roomAllowsEditing = false
    }
    #endif

    private init(document: RustEditorDocument, font: NSFont, minimumLineHeight: CGFloat = 0) {
        editor = RustEditorView(document: document, font: font, minimumLineHeight: minimumLineHeight)
        scroll.documentView = editor
        scroll.hasVerticalScroller = true
        scroll.autohidesScrollers = true
        scroll.borderType = .noBorder
        scroll.drawsBackground = false
        scroll.contentView.postsFrameChangedNotifications = true
        scroll.contentView.postsBoundsChangedNotifications = true
        NotificationCenter.default.addObserver(
            editor, selector: #selector(RustEditorView.resizeDocument),
            name: NSView.frameDidChangeNotification, object: scroll.contentView
        )
        NotificationCenter.default.addObserver(
            editor, selector: #selector(RustEditorView.updateBlockViews),
            name: NSView.boundsDidChangeNotification, object: scroll.contentView
        )
        editor.resizeDocument()
    }
}

private final class EditorInsertionIndicator: NSTextInsertionIndicator {
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
}

public final class RustEditorView: NSView, NSUserInterfaceValidations, NSDraggingSource, @preconcurrency NSTextInputClient {
    private static let shortcutMonitor = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { event in
        guard let editor = event.window?.firstResponder as? RustEditorView,
              editor.handleEditorShortcut(event) else { return event }
        return nil
    }
    public let document: RustEditorDocument
    private(set) var font: NSFont
    private let minimumLineHeight: CGFloat
    private var rowHeight: CGFloat
    private var baseline: CGFloat
    private let lineInset: CGFloat = 5
    private var viewportWidth: CGFloat { enclosingScrollView?.contentSize.width ?? bounds.width }
    public var blockViewportWidth: CGFloat { max(0, viewportWidth - 2 * lineInset) }
    private var columnBudget: Int { max(64, Int(viewportWidth / font.pointSize) * 8) }
    private var columnAdvance: CGFloat { horizontalFont.advance }
    private var horizontalFont: HorizontalFont

    private static func horizontalMetrics(for font: NSFont) -> HorizontalFont {
        HorizontalFont(
            core: font as CTFont, monospaced: font.fontDescriptor.symbolicTraits.contains(.monoSpace),
            systemMonospace: font.fontName == NSFont.monospacedSystemFont(ofSize: font.pointSize, weight: .regular).fontName,
            advance: max(1, ("M" as NSString).size(withAttributes: [.font: font]).width),
            tabInterval: NSParagraphStyle.default.tabStops.first?.location ?? 28
        )
    }
    /// Opt-in wrapping of authored lines. The unwrapped native profile remains the default.
    public var wrapsSourceLines = false {
        didSet {
            if oldValue != wrapsSourceLines {
                longLineWindow = nil
                refreshWrap(invalidating: true)
                resizeDocument()
            }
        }
    }
    private var wrapLayout: MeasuredWrapLayout?
    private var provisionalProse: EditorProseIndex?
    private var measuredLines: Set<Int> = []
    private var measuredParagraphs: Set<Int> = []
    private var wrappedLines: [Int: [WrappedFragment]] = [:]
    private var wrappedParagraphEnds: [Int: Int] = [:]
    private var paragraphReveals: [Int: Set<String>] = [:]
    private var dirtyParagraphs: Set<Int> = []
    private static let wrapMeasurementUnitLimit = 32_768
    private var wrapMeasurements: [WrapMeasurementKey: WrapMeasurements] = [:]
    private nonisolated static let wholeLineWrapLimit = 131_072
    private static let largeLineWrapLimit = 2_097_152
    private nonisolated static let largeLineShapeWindow = 32_768
    private nonisolated static let largeLineRowLimit = 65_536
    private static let longWrapViewportBudget = 2 * wholeLineWrapLimit
    private static let longWrapAttachmentLimit = 128
    private var longWrapRows: [Int: LongWrapResult] = [:]
    // Keep two layouts for one oversized line near the viewport. The
    // layouts depend on width and share the line's lexical index.
    private var recentLargeWraps: [(width: CGFloat, result: LongWrapResult, codeIndex: LongCodeWrapIndex?)] = []
    package var cachedLargeCodeWrapIndex: AnyObject? { recentLargeWraps.last?.codeIndex }
    private var longWrapGeometry: [Int: LongWrapMeasurement] = [:]
    private var recentLongWrapMeasurement: LongWrapMeasurement?
    package func cachedLongWrapGeometry(forSourceLine line: Int) -> AnyObject? {
        longWrapGeometry[line]?.geometry
    }
    private var installedLongWrap: [Int: UUID] = [:]
    private var longWrapRequest: (id: UUID, inputs: [LongWrapInput], task: Task<Void, Never>)?
    private var longWrapAnchor: (line: Int, offset: Int, visibleCaret: Int?)?
    private(set) package var wrapMeasurementUnits = 0
    package func cachedWrapMeasurement(forSourceLine line: Int) -> AnyObject? {
        wrapMeasurements[.line(line)]
    }
    package func cachedWrapMeasurement(forParagraphStartingAt line: Int) -> AnyObject? {
        wrapMeasurements[.paragraph(line)]
    }

    package var wrapCacheEntryCount: Int { max(measuredLines.count + measuredParagraphs.count, wrappedLines.count) }
    package var paragraphIndexEntryCount: Int { presentation?.paragraphIndexEntryCount ?? 0 }

    // Observe installed rows without shaping offscreen text.
    package func hasInstalledWrap(forSourceLine line: Int) -> Bool {
        let width = max(0, (enclosingScrollView?.contentSize.width ?? 0) - 2 * lineInset)
        return wrapsSourceLines && width == wrapWidth && wrapLayout?.matches(document.snapshot()) == true
            && (wrappedLines[line]?.count ?? 0) > 1
    }

    private func wrapOwner(_ line: Int) -> Int {
        wrapLayout?.row(line: line)?.first_line ?? line
    }
    private var wrapWidth: CGFloat = 0
    private var refreshingWrap = false
    private let largeCodeScopeWorker = LargeCodeScopeWorker()
    private var largeCodeScope: (region: CodeWrapRegion, scope: CodeWrapScope?)?
    private var largeCodeScopeRequest: (id: UUID, region: CodeWrapRegion, task: Task<Void, Never>)?
    private var codeScopeNeedsLayout = false
    package func hasLargeCodeWrapScope(forSourceLine line: Int) -> Bool {
        guard let largeCodeScope else { return false }
        return largeCodeScope.scope != nil && largeCodeScope.region.lines.contains(line) && !codeScopeNeedsLayout
    }
    /// Changes when the surface installs or retires a full presentation.
    public private(set) var presentationGeneration: UInt64 = 0
    public var hasPresentation: Bool { presentation != nil }
    private var presentation: EditorPresentation? {
        didSet {
            presentationGeneration &+= 1
            resetLargeCodeScope()
            if presentation != nil { provisionalProse = nil }
            if let presentation {
                inlineSizes = inlineSizes.filter { presentation.inlineIDs.contains($0.key) }
            } else {
                let hadViews = !blockViews.isEmpty
                for view in blockViews.values { view.removeFromSuperview() }
                blockViews.removeAll()
                inlineSizes.removeAll()
                inlineMounts.removeAll()
                if hadViews { window?.invalidateCursorRects(for: self) }
            }
            refreshWrap(invalidating: true)
        }
    }
    public var sourceBackgroundColor: NSColor? { didSet { needsDisplay = true } }
    public var sourceForegroundColor: NSColor? { didSet { needsDisplay = true } }

    public func recolorForeground(_ palette: [NSColor]) {
        guard let foreground else { return }
        _ = presentForeground(foreground.styles, palette: palette)
    }

    private var authoredRanges: (source: RustEditorSnapshot, ranges: [Range<Int>])?

    /// Fade painted text only while the installed snapshot is current.
    public func presentAuthorship(_ ranges: [Range<Int>], in snapshot: RustEditorSnapshot) {
        guard snapshot.matches(document.snapshot()) else { return }
        if let current = authoredRanges, current.source.matches(snapshot), current.ranges == ranges { return }
        if authoredRanges == nil && ranges.isEmpty { return }
        authoredRanges = ranges.isEmpty ? nil : (snapshot, ranges)
        needsDisplay = true
    }

    private var foreground: (styles: EditorStyleIndex, palette: [NSColor])?
    private var occurrences: (source: RustEditorSnapshot, marks: [(NSRange, Bool)])?
    private var diagnosticMarks: (source: RustEditorSnapshot, marks: [(NSRange, Int)])?

    public func presentOccurrences(_ marks: [(NSRange, Bool)], in source: RustEditorSnapshot) {
        guard source.matches(document.snapshot()) else { return }
        occurrences = marks.isEmpty ? nil : (source, marks)
        needsDisplay = true
    }

    public func presentDiagnosticMarks(_ marks: [(NSRange, Int)], in source: RustEditorSnapshot) {
        guard source.matches(document.snapshot()) else { return }
        let mapped = marks.filter { range, _ in
            range.location >= 0 && range.location < source.length &&
                range.length > 0 && range.length <= source.length - range.location
        }
        diagnosticMarks = mapped.isEmpty ? nil : (source, mapped)
        needsDisplay = true
    }
    private var blockViews: [String: NSView] = [:]
    private var inlineSizes: [String: CGSize] = [:]
    private var inlineMounts: [String: UUID] = [:]
    private var installingPresentation = false
    private var anchor = 0
    private var caret = 0
    private var insertionIndicator: EditorInsertionIndicator?
    private var insertionUpdatePending = false
    private var accessibilityUpdatePending = false
    private var accessibilityValueChanged = false
    private var lastAccessibilitySelection: NSRange?
    private var composition: MarkedComposition?
    private var compositionLayout: CompositionLayout?
    private var longLineWindow: (line: Int, start: Int, shift: CGFloat)?
    private var horizontalExtent: CGFloat = 0
    private var widestHorizontalLine: Int?
    private var horizontalMeasurements: [Int: HorizontalMetrics] = [:]
    private var horizontalRequest: HorizontalRequest?
    private var horizontalTask: Task<Void, Never>?
    private var lastHorizontalOrigin: CGFloat = 0
    private var lastVerticalOrigin: CGFloat = -1
    private var cursorViewport = NSRect.null
    private var verticalPosition: (x: CGFloat?, fragment: Int?)?
    public var isEditable = true { didSet { if oldValue != isEditable { refreshEditingAppearance() } } }
    public var permitsEdit: (() -> Bool)? { didSet { refreshEditingAppearance() } }
    package var privatePasteboard: NSPasteboard?
    public var didEdit: ((RustEditorSnapshot, NSRange) -> Void)?
    /// Offer keyboard input before it edits source. A nil value is Backspace.
    /// Paste, drop and marked-text commit keep their existing input paths.
    public var handleTypedSourceInput: ((String?) -> Bool)?
    public var handleSourceInput: ((Range<Int>, String, Int?) -> Bool)?
    public var handleInputCommand: ((Selector) -> Bool)?
    public var followSourceLink: ((NSRange) -> Bool)?
    #if HICKORY_EDITOR_COLLABORATION
    public var didProduceUpdate: ((Data) -> Void)?
    public var didApplyRemote: ((RustEditorSnapshot, NSRange) -> Void)?
    fileprivate var roomAllowsEditing = true { didSet { if oldValue != roomAllowsEditing { refreshEditingAppearance() } } }
    fileprivate var roomSelectionChanged: (() -> Void)?
    fileprivate var activeSourceCaret: Int { caret }
    private var peerCarets: [UInt32: Data] = [:]
    #endif
    public var didSelect: ((NSRange) -> Void)?
    public var didRevealProjectedSource: (() -> Void)?
    public var documentUndoManager: UndoManager?

    init(document: RustEditorDocument, font: NSFont, minimumLineHeight: CGFloat = 0) {
        self.document = document
        self.font = font
        self.minimumLineHeight = minimumLineHeight
        horizontalFont = Self.horizontalMetrics(for: font)
        (rowHeight, baseline) = Self.verticalMetrics(for: font, minimumLineHeight: minimumLineHeight)
        super.init(frame: .zero)
        registerForDraggedTypes([.string])
    }

    private static func verticalMetrics(for font: NSFont, minimumLineHeight: CGFloat) -> (CGFloat, CGFloat) {
        let layout = NSLayoutManager()
        let nativeHeight = layout.defaultLineHeight(for: font)
        let height = max(nativeHeight, minimumLineHeight)
        return (height, layout.defaultBaselineOffset(for: font) + (height - nativeHeight) / 2)
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) { fatalError("Use init(document:font:)") }


    public override var isFlipped: Bool { true }
    public override var isOpaque: Bool { true }
    public override var acceptsFirstResponder: Bool { true }
    public override var undoManager: UndoManager? { documentUndoManager ?? window?.undoManager }

    /// A live replica tracks source edits by transaction rather than absolute ranges.
    public var usesReplicaUndo: Bool {
        #if HICKORY_EDITOR_COLLABORATION
        document.replica?.usesLocalHistory == true
        #else
        false
        #endif
    }

    public var sourceSelection: NSRange {
        NSRange(location: min(anchor, caret), length: abs(caret - anchor))
    }

    public func setCaret(_ offset: Int) {
        guard document.snapshot().line(at: offset) != nil else { return }
        select(offset)
    }

    @discardableResult
    public func setSelection(_ range: NSRange, reveal: Bool = true) -> Bool {
        let snapshot = document.snapshot()
        guard range.location >= 0, range.location <= snapshot.length,
              range.length >= 0, range.length <= snapshot.length - range.location,
              snapshot.line(at: range.location) != nil, snapshot.line(at: NSMaxRange(range)) != nil else { return false }
        discardComposition()
        updateSelection(range, in: snapshot)
        if reveal { revealCaret() }
        updateBlockViews()
        needsDisplay = true
        scheduleAccessibilityUpdate()
        didSelect?(sourceSelection)
        #if HICKORY_EDITOR_COLLABORATION
        roomSelectionChanged?()
        #endif
        return true
    }

    public func visibleSourceRows() -> [(line: Int, y: CGFloat, height: CGFloat)] {
        let viewport = visibleRect
        guard !viewport.isEmpty else { return [] }
        if wrapLayout != nil || presentation != nil {
            var rows: [(Int, CGFloat, CGFloat)] = []
            visitDisplayRows(in: viewport) { row, top, height in rows.append((row.first_line, top - viewport.minY, height)) }
            return rows
        }
        let start = max(0, Int(floor(viewport.minY / rowHeight)))
        let end = min(document.snapshot().lineCount, Int(ceil(viewport.maxY / rowHeight)))
        guard start < end else { return [] }
        return (start..<end).map { ($0, CGFloat($0) * rowHeight - viewport.minY, rowHeight) }
    }

    public func scroll(toLine line: Int) -> Bool {
        guard let source = document.snapshot().line(line) else { return false }
        func lineTop() -> CGFloat {
            displayRow(line: line).map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
        }
        if wrapsSourceLines, let scroll = enclosingScrollView {
            let clip = scroll.contentView
            func positionTarget() {
                let target = lineTop() + continuationOffset(line: line, caret: source.lowerBound)
                let y = min(target, max(0, frame.height - clip.bounds.height))
                guard y != clip.bounds.origin.y else { return }
                clip.scroll(to: NSPoint(x: clip.bounds.origin.x, y: y))
                scroll.reflectScrolledClipView(clip)
            }
            // The provisional clamp near the end of the document can land
            // before rows that grow when wrapped. Resolve the same authored
            // target again once the destination viewport has measurements.
            positionTarget()
            refreshWrap()
            positionTarget()
            return true
        }
        scrollToVisible(NSRect(x: visibleRect.minX, y: lineTop(), width: 1, height: rowHeight))
        return true
    }

    /// Adopt an authoritative workspace revision while keeping this view mounted.
    public func synchronize(source: String, selection: NSRange) {
        let base = document.snapshot()
        guard document.synchronize(source, in: base) else { return }
        didSynchronize(selection: selection)
    }

    public func synchronize(source: RustEditorSnapshot, selection: NSRange) {
        let base = document.snapshot()
        guard document.synchronize(source, in: base) else { return }
        didSynchronize(selection: selection)
    }

    private func didSynchronize(selection: NSRange) {
        discardComposition()
        undoManager?.removeAllActions(withTarget: self)
        presentation = nil
        foreground = nil
        updateSelection(selection, in: document.snapshot())
        longLineWindow = nil
        horizontalExtent = 0
        refreshLongLineWindow(source: document.snapshot())
        resizeDocument()
        scheduleAccessibilityUpdate(textChanged: true)
    }

    #if HICKORY_EDITOR_COLLABORATION
    /// Merge remote history on the UI thread without treating it as local input.
    @discardableResult
    public func applyRemote(_ update: Data) -> Bool {
        guard let replica = document.replica else { return false }
        // During admission, accumulate the server replica independently of
        // the mounted read-only preview. The handshake decides the handoff.
        if document.hasSavedPreview { return replica.merge(update) >= 0 }
        let result = applyReplicaChange(replica, mutate: { replica.merge(update) })
        if result > 0 { didApplyRemote?(document.snapshot(), sourceSelection) }
        return result >= 0
    }

    // Both peer updates and local history replay need the same relative
    // selection and viewport anchors before Yrs changes the visible snapshot.
    private func applyReplicaChange(_ replica: RustEditorReplica, mutate: () -> Int32) -> Int32 {
        let base = document.snapshot(), previousAnchor = anchor, previousCaret = caret
        let anchorPosition = base.length == 0 ? nil : replica.relativePosition(in: base, offset: anchor, rightAffinity: anchor <= caret)
        let caretPosition = anchor == caret ? anchorPosition : replica.relativePosition(in: base, offset: caret, rightAffinity: caret < anchor)
        let scroll = enclosingScrollView
        let origin = scroll?.contentView.bounds.origin ?? .zero
        let projected = displayRow(y: origin.y)
        let first = projected?.first_line ?? Int(floor(origin.y / rowHeight))
        let firstY = projected.map { EditorPresentation.points($0.top) } ?? CGFloat(first) * rowHeight
        let viewportPosition = base.length == 0 ? nil : base.line(first).flatMap { replica.relativePosition(in: base, offset: $0.lowerBound) }
        let result = mutate()
        guard result > 0 else {
            if result == 0 { needsDisplay = true } // A previously unknown anchor may resolve now.
            return result
        }
        discardComposition()
        let current = document.snapshot()
        verticalPosition = nil
        anchor = boundary(current, min(current.length, anchorPosition.flatMap(replica.resolve) ?? previousAnchor), movingBack: true)
        caret = boundary(current, min(current.length, caretPosition.flatMap(replica.resolve) ?? previousCaret), movingBack: true)
        // A replica that opted out of Yrs history still has absolute AppKit
        // records. Intervening changes can move those ranges.
        if !replica.usesLocalHistory { undoManager?.removeAllActions(withTarget: self) }
        presentation = nil
        foreground = nil
        longLineWindow = nil
        refreshLongLineWindow(source: current)
        resizeDocument()
        if let scroll, let offset = viewportPosition.flatMap(replica.resolve), let line = current.line(at: offset) {
            let clip = scroll.contentView
            let row = displayRow(line: line)
            let top = row.map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
            let height = row.map { EditorPresentation.points($0.height) } ?? rowHeight
            let y = top + min(max(0, origin.y - firstY), max(0, height - 1))
            clip.scroll(to: NSPoint(x: origin.x, y: min(y, max(0, frame.height - clip.bounds.height))))
            scroll.reflectScrolledClipView(clip)
        }
        scheduleAccessibilityUpdate(textChanged: true)
        return result
    }

    public func setPeerCaret(clientID: UInt32, relativePosition: Data?) {
        guard let replica = document.replica, replica.clientID != clientID else { return }
        peerCarets[clientID] = relativePosition
        needsDisplay = true
    }

    public func peerCaretOffset(clientID: UInt32) -> Int? {
        guard let replica = document.replica, let position = peerCarets[clientID] else { return nil }
        return replica.resolve(position)
    }
    #endif

    private func updateSelection(_ selection: NSRange, in snapshot: RustEditorSnapshot) {
        verticalPosition = nil
        let start = min(max(0, selection.location), snapshot.length)
        let end = start + min(max(0, selection.length), snapshot.length - start)
        anchor = boundary(snapshot, start, movingBack: true)
        caret = boundary(snapshot, end, movingBack: true)
    }

    @discardableResult
    public func present(source: RustEditorSnapshot, blocks: [EditorBlock], styles: [EditorSpan],
                        inlineViews: [EditorInlineView] = [], codeLines: IndexSet = [],
                        proseParagraphs: [Range<Int>] = []) -> Bool {
        let spans = styles.enumerated().map { EditorStyleIndex.Span(range: $0.element.range, paletteIndex: $0.offset) }
        guard let indexed = EditorStyleIndex(source: source, spans: spans) else { return false }
        return present(blocks: blocks, styles: indexed, palette: styles.map(\.attributes), inlineViews: inlineViews,
                       codeLines: codeLines, proseParagraphs: proseParagraphs)
    }

    @discardableResult
    public func present(blocks: [EditorBlock], styles: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]],
                        inlineViews: [EditorInlineView] = [], codeLines: IndexSet = [],
                        proseParagraphs: [Range<Int>] = []) -> Bool {
        guard styles.source.matches(document.snapshot()),
              let prose = EditorProseIndex(source: styles.source, paragraphs: proseParagraphs) else { return false }
        return present(blocks: blocks, styles: styles, palette: palette, inlineViews: inlineViews,
                       codeLines: codeLines, proseIndex: prose)
    }

    @discardableResult
    public func present(blocks: [EditorBlock], styles: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]],
                        inlineViews: [EditorInlineView] = [], codeLines: IndexSet = [],
                        proseIndex: EditorProseIndex) -> Bool {
        guard styles.source.matches(proseIndex.source), styles.source.matches(document.snapshot()),
              let prepared = EditorPresentation(rowHeight: rowHeight, blocks: blocks, styles: styles,
                                                palette: palette, inlineViews: inlineViews, codeLines: codeLines,
                                                proseIndex: proseIndex),
              let line = styles.source.line(at: caret),
              prepared.row(forLine: line)?.is_block == 0 else { return false }
        installPresentation(prepared, source: styles.source)
        return true
    }

    /// Replace measured appearance on the mounted view, retaining its source and history.
    public func setSourceFont(_ value: NSFont, palette: [[NSAttributedString.Key: Any]]) {
        let (height, _) = Self.verticalMetrics(for: value, minimumLineHeight: minimumLineHeight)
        let updated = presentation?.restyled(rowHeight: height, palette: palette)
        guard presentation == nil || updated != nil else { return }
        guard font != value || updated != nil else { return }
        installPresentation(updated, source: document.snapshot(), font: value)
    }

    private func installPresentation(_ prepared: EditorPresentation?, source: RustEditorSnapshot, font newFont: NSFont? = nil) {
        let scroll = enclosingScrollView
        let origin = scroll?.contentView.bounds.origin ?? .zero
        let previous = displayRow(y: origin.y)
        let firstLine = previous?.first_line ?? Int(floor(origin.y / rowHeight))
        let previousTop = previous.map { EditorPresentation.points($0.top) } ?? CGFloat(firstLine) * rowHeight
        let displacement = max(0, origin.y - previousTop)
        let wasWrapped = wrappedLines[firstLine] != nil
        let anchor = wrappedLines[firstLine].map { fragments in
            fragments[min(fragments.count - 1, Int(displacement / rowHeight))].source.lowerBound
        } ?? source.line(firstLine)?.lowerBound
        let previousRowHeight = rowHeight
        installingPresentation = true
        defer {
            installingPresentation = false
            updateBlockViews()
        }
        if let newFont, newFont != font {
            font = newFont
            (rowHeight, baseline) = Self.verticalMetrics(for: font, minimumLineHeight: minimumLineHeight)
            horizontalFont = Self.horizontalMetrics(for: font)
            cancelHorizontalMeasurements()
            horizontalExtent = 0
            widestHorizontalLine = nil
            longLineWindow = nil
            compositionLayout = nil
        }
        presentation = prepared
        resizeDocument()
        if let scroll, let anchor, let line = source.line(at: anchor) {
            let clip = scroll.contentView
            let row = displayRow(line: line)
            let rowTop = row.map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
            let height = row.map { EditorPresentation.points($0.height) } ?? rowHeight
            let within = wasWrapped || wrappedLines[wrapOwner(line)] != nil
                ? displacement.truncatingRemainder(dividingBy: previousRowHeight) : displacement
            let offset = min(continuationOffset(line: line, caret: anchor) + within, max(0, height - 1))
            let maximum = max(0, frame.height - clip.bounds.height)
            clip.scroll(to: NSPoint(x: origin.x, y: min(rowTop + offset, maximum)))
            scroll.reflectScrolledClipView(clip)
        }
        needsDisplay = true
    }

    /// A reconciled projection may reuse the current mounted attachment,
    /// after its host checks the content against the new parse.
    public func mountedBlock(at line: Int) -> (id: String, view: NSView)? {
        guard let presentation, let row = presentation.row(forLine: line), row.is_block == 1,
              row.first_line == line, let id = presentation.blocks[row.block_index].viewID,
              let view = blockViews[id] else { return nil }
        return (id, view)
    }

    public func mountedInline(line: Int, range: Range<Int>) -> (id: String, view: NSView)? {
        guard let id = presentation?.inlineViews[line]?.first(where: { $0.range == range })?.id,
              let view = blockViews[id] else { return nil }
        return (id, view)
    }

    /// Install colors for an exact source snapshot without changing row layout.
    @discardableResult
    public func presentForeground(_ styles: EditorStyleIndex?, palette: [NSColor] = []) -> Bool {
        if let styles {
            guard styles.source.matches(document.snapshot()), styles.lastPaletteIndex < palette.count else { return false }
            foreground = (styles, palette)
        } else {
            foreground = nil
        }
        needsDisplay = true
        return true
    }

    public override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        let notifications = NotificationCenter.default
        notifications.removeObserver(self, name: NSWindow.didBecomeKeyNotification, object: nil)
        notifications.removeObserver(self, name: NSWindow.didResignKeyNotification, object: nil)
        if let window {
            _ = Self.shortcutMonitor
            for name in [NSWindow.didBecomeKeyNotification, NSWindow.didResignKeyNotification] {
                notifications.addObserver(self, selector: #selector(insertionFocusChanged(_:)), name: name, object: window)
            }
        } else {
            largeCodeScopeRequest?.task.cancel()
            largeCodeScopeRequest = nil
        }
        updateBlockViews()
    }

    @objc func updateBlockViews() {
        guard !installingPresentation else { return }
        var cursorChanged = false
        defer {
            if cursorChanged { window?.invalidateCursorRects(for: self) }
            scheduleInsertionIndicator()
            if composition != nil { inputContext?.invalidateCharacterCoordinates() }
        }
        refreshWrap()
        refreshCompositionLayout()
        let viewport = visibleRect
        if cursorViewport != viewport {
            cursorViewport = viewport
            cursorChanged = true
        }
        if lastHorizontalOrigin != viewport.minX {
            lastHorizontalOrigin = viewport.minX
            needsDisplay = true
        }
        if lastVerticalOrigin != viewport.minY {
            lastVerticalOrigin = viewport.minY
            if refreshHorizontalExtent() { resizeDocument() }
        }
        guard let presentation, window != nil else {
            if !blockViews.isEmpty { cursorChanged = true }
            for view in blockViews.values { view.removeFromSuperview() }
            blockViews.removeAll()
            inlineSizes.removeAll()
            inlineMounts.removeAll()
            return
        }
        let snapshot = document.snapshot()
        var visible: [String: (frame: NSRect, make: @MainActor () -> NSView?, ready: Bool)] = [:]
        func collectInline(line index: Int, y: CGFloat, source: RustEditorSnapshot, fragment: WrappedFragment? = nil) {
            if fragment == nil {
                let sourceLines = composition.flatMap { source === $0.preview ? $0.sourceLines(forPreviewLine: index) : nil } ?? [index]
                guard sourceLines.contains(where: { presentation.inlineViews[$0] != nil }) else { return }
            }
            guard let line = shapeText(index, source: source, presentation: presentation, fragment: fragment?.source) else { return }
            for (attachment, rect) in line.inlineFrames {
                let frame = rect.offsetBy(dx: line.xOrigin + (fragment?.indent ?? 0), dy: y)
                guard frame.intersects(visibleRect) else { continue }
                visible[attachment.id] = (frame, { [weak self] in
                    let mount = UUID()
                    self?.inlineMounts[attachment.id] = mount
                    return attachment.makeView { size in
                        Task { @MainActor [weak self] in self?.measureInlineView(attachment.id, mount: mount, size: size) }
                    }
                }, inlineSizes[attachment.id] != nil)
            }
        }
        visitDisplayRows(in: visibleRect) { row, y, height in
            if let layout = compositionLayout, row.first_line == layout.sourceLines.lowerBound {
                layout.visitPreviewRows(in: viewport) { line, top in
                    if layout.foldedParagraph?.lowerBound == line, let fragments = layout.fragments[line] {
                        visitWrappedFragments(fragments, top: top, in: viewport) { fragment, y in
                            collectInline(line: line, y: y, source: layout.preview, fragment: fragment)
                        }
                    } else {
                        collectInline(line: line, y: top, source: layout.preview)
                    }
                }
            } else if let rich = presentation.row(forLine: row.first_line), rich.is_block == 1 {
                let block = presentation.blocks[rich.block_index]
                if let id = block.viewID {
                    visible[id] = (NSRect(x: visibleRect.minX + lineInset, y: y, width: blockViewportWidth, height: height), { block.makeView?() }, true)
                }
            } else if let fragments = wrappedLines[row.first_line] {
                let end = wrappedParagraphEnds[row.first_line] ?? row.end_line
                guard (row.first_line..<end).contains(where: { presentation.inlineViews[$0] != nil }) else { return }
                visitWrappedFragments(fragments, top: y, in: viewport) { fragment, top in
                    collectInline(line: row.first_line, y: top, source: snapshot, fragment: fragment)
                }
            } else {
                collectInline(line: row.first_line, y: y, source: snapshot)
            }
        }
        for id in Array(blockViews.keys) where visible[id] == nil {
            blockViews.removeValue(forKey: id)?.removeFromSuperview()
            cursorChanged = true
            if !presentation.paragraphInlineIDs.contains(id) { inlineSizes.removeValue(forKey: id) }
            inlineMounts.removeValue(forKey: id)
        }
        for (id, item) in visible {
            guard let view = blockViews[id] ?? item.make() else { continue }
            if view.frame != item.frame {
                view.frame = item.frame
                cursorChanged = true
            }
            let alpha: CGFloat = item.ready ? 1 : 0
            if view.alphaValue != alpha {
                view.alphaValue = alpha
                cursorChanged = true
            }
            if view.superview !== self {
                blockViews[id] = view
                addSubview(view)
                cursorChanged = true
            }
        }
    }

    private func measureInlineView(_ id: String, mount: UUID, size: CGSize) {
        guard inlineMounts[id] == mount, let presentation, presentation.matches(document.snapshot()),
              let attachment = presentation.inlineViews.values.lazy.flatMap({ $0 }).first(where: { $0.id == id }),
              size.width.isFinite, size.height.isFinite, size.width > 0, size.height > 0 else { return }
        let width = ceil(size.width * min(1, rowHeight / size.height))
        let measured = CGSize(width: max(1, width), height: min(rowHeight, size.height))
        guard inlineSizes[id] != measured else { return }
        inlineSizes[id] = measured
        if let lines = presentation.paragraph(at: attachment.line) { dirtyParagraphs.insert(lines.lowerBound) }
        if compositionLayout?.foldedParagraph?.contains(attachment.line) == true {
            compositionLayout = nil
            resizeDocument()
        }
        needsDisplay = true
        updateBlockViews()
    }

    @objc func resizeDocument() {
        refreshWrap()
        refreshCompositionLayout()
        _ = refreshHorizontalExtent()
        let viewport = enclosingScrollView?.contentSize ?? .zero
        let height = wrapLayout.map { EditorPresentation.points($0.height) }
            ?? presentation?.height ?? CGFloat(inputSnapshot.lineCount) * rowHeight
        let width = wrapsSourceLines ? viewport.width : max(viewport.width, horizontalExtent)
        let contentHeight = max(viewport.height, height + (compositionLayout?.heightDelta ?? 0))
        let shrink = frame.height - contentHeight
        // Keep one row of slack during a small marked-text shrink when the
        // difference is subpixel at scrollbar scale. The draft still has its
        // exact input geometry. Commit and cancellation restore the full size.
        let keepHeight = composition != nil && !wrapsSourceLines && width == frame.width
            && shrink > 0 && shrink <= rowHeight
            && shrink * viewport.height * (window?.backingScaleFactor ?? 1) < contentHeight
        let size = NSSize(width: width, height: keepHeight ? frame.height : contentHeight)
        if let scroll = enclosingScrollView, scroll.hasHorizontalScroller != (width > viewport.width) {
            scroll.hasHorizontalScroller = width > viewport.width
        }
        if frame.size != size {
            setFrameSize(size)
            updateBlockViews()
        }
        if let scroll = enclosingScrollView {
            let clip = scroll.contentView
            let origin = clip.bounds.origin
            let maximum = max(0, frame.width - clip.bounds.width)
            let x = min(maximum, max(0, origin.x))
            if origin.x != x {
                clip.scroll(to: NSPoint(x: x, y: origin.y))
                scroll.reflectScrolledClipView(clip)
            }
        }
        needsDisplay = true
        scheduleInsertionIndicator()
    }

    @discardableResult private func refreshHorizontalExtent() -> Bool {
        guard !wrapsSourceLines, let scroll = enclosingScrollView, scroll.contentSize.width > 0 else {
            cancelHorizontalMeasurements()
            return false
        }
        let source = document.snapshot()
        let top = scroll.contentView.bounds.minY
        let first = displayRow(y: top)?.first_line ?? max(0, Int(top / rowHeight))
        let count = min(64, Int(scroll.contentSize.height / rowHeight) + 2)
        let last = min(source.lineCount, first + count)
        let previous = horizontalExtent
        if first < last {
            prepareHorizontalMeasurements(in: source, lines: first..<last, minimum: max(8, Int(viewportWidth / (2 * font.pointSize))))
            for line in first..<last where presentation?.row(forLine: line)?.is_block != 1 {
                reserveHorizontalSpace(for: line, in: source)
            }
        }
        return previous != horizontalExtent
    }

    private func reserveHorizontalSpace(for line: Int, in source: RustEditorSnapshot) {
        guard let range = source.line(line) else { return }
        let width: CGFloat
        if let measured = horizontalMetrics(for: line, source: source) { width = measured.width }
        else { width = CGFloat(contentEnd(of: range, in: source) - range.lowerBound) * columnAdvance }
        if width + 2 * lineInset > horizontalExtent {
            horizontalExtent = width + 2 * lineInset
            widestHorizontalLine = line
        }
    }

    private func contentEnd(of line: Range<Int>, in source: RustEditorSnapshot) -> Int {
        let start = boundary(source, max(line.lowerBound, line.upperBound - 2), movingBack: true)
        let ending = source.string(in: start..<line.upperBound)
        let terminator = ending?.last.flatMap { $0.isNewline ? String($0).utf16.count : nil } ?? 0
        return line.upperBound - terminator
    }

    private func displayRow(line: Int) -> HickEditorLayoutRow? {
        sourceLayoutRow(line: line).map(adjustedForComposition)
    }

    private func sourceLayoutRow(line: Int) -> HickEditorLayoutRow? {
        guard let wrapLayout else { return presentation?.row(forLine: line) }
        return wrapLayout.row(line: line)
    }

    private func displayRow(y: CGFloat) -> HickEditorLayoutRow? {
        guard let draft = compositionLayout, y >= draft.top else { return sourceLayoutRow(y: y) }
        if y < draft.bottom { return draft.displayedRow }
        return sourceLayoutRow(y: y - draft.heightDelta).map(adjustedForComposition)
    }

    private func sourceLayoutRow(y: CGFloat) -> HickEditorLayoutRow? {
        guard let wrapLayout else { return presentation?.row(at: y) }
        return EditorPresentation.units(y).flatMap { wrapLayout.row(y: $0) }
    }

    private func visitDisplayRows(in rect: NSRect, body: (HickEditorLayoutRow, CGFloat, CGFloat) -> Void) {
        if wrapLayout == nil && compositionLayout == nil { presentation?.visitRows(in: rect, body); return }
        var y = max(0, rect.minY)
        while y < rect.maxY, let row = displayRow(y: y) {
            let top = EditorPresentation.points(row.top), height = EditorPresentation.points(row.height)
            body(row, top, height)
            y = top + height
        }
    }

    // A single authored row can fill many viewports after wrapping.
    // Derive its intersecting fragment indexes from the same row height
    // used for drawing and hit testing.
    private func visitWrappedFragments(_ fragments: [WrappedFragment], top: CGFloat, in rect: NSRect,
                                       _ visit: (WrappedFragment, CGFloat) -> Void) {
        let first = max(0, Int(floor((rect.minY - top) / rowHeight)))
        let end = min(fragments.count, Int(ceil((rect.maxY - top) / rowHeight)))
        guard first < end else { return }
        for index in first..<end {
            visit(fragments[index], top + CGFloat(index) * rowHeight)
        }
    }

    private func refreshWrap(invalidating: Bool = false) {
        guard !refreshingWrap else { return }
        let width = max(0, (enclosingScrollView?.contentSize.width ?? 0) - 2 * lineInset)
        guard wrapsSourceLines && width >= 1 || wrapLayout != nil else { return }
        refreshingWrap = true
        defer { refreshingWrap = false }
        let snapshot = document.snapshot()
        if let provisionalProse, !provisionalProse.source.matches(snapshot) { self.provisionalProse = nil }
        let clip = enclosingScrollView?.contentView
        let origin = clip?.bounds.origin ?? .zero
        let known = displayRow(y: origin.y)
        let first = min(snapshot.lineCount - 1, known?.first_line ?? Int(max(0, origin.y) / rowHeight))
        let firstY = known.map { EditorPresentation.points($0.top) } ?? CGFloat(first) * rowHeight
        let displacement = max(0, origin.y - firstY)
        let fallbackCaretLine = longLineWindow.flatMap { window -> Int? in
            guard window.line == snapshot.line(at: caret), wrappedLines[window.line] == nil,
                  let row = displayRow(line: window.line), let bounds = clip?.bounds else { return nil }
            let top = EditorPresentation.points(row.top)
            return top < bounds.maxY && top + rowHeight > bounds.minY ? window.line : nil
        }
        let oldFragment = wrappedLines[first].map { fragments in
            fragments[min(fragments.count - 1, Int(displacement / rowHeight))].source.lowerBound
        }
        // Width changes retire visual rows. Source and presentation changes
        // retire the mounted measurements. The worker can validate a recent
        // whole-line measurement against the new inputs before reusing it.
        let sourceChanged = wrapLayout.map { !$0.matches(snapshot) } ?? false
        let inputsChanged = invalidating || sourceChanged
        if sourceChanged || !wrapsSourceLines { resetLargeCodeScope() }
        let contextChanged = composition == nil && codeScopeNeedsLayout
        if contextChanged {
            codeScopeNeedsLayout = false
            recentLargeWraps.removeAll()
        }
        if inputsChanged || !wrapsSourceLines || width < 1 {
            wrapMeasurements.removeAll()
            longWrapGeometry.removeAll()
            recentLargeWraps.removeAll()
            wrapMeasurementUnits = 0
        }
        let clear = inputsChanged || contextChanged || width != wrapWidth
        if clear || !wrapsSourceLines {
            if sourceChanged || !wrapsSourceLines {
                longWrapAnchor = nil
            } else if longWrapRows[first] != nil, let rows = wrappedLines[first], let oldFragment {
                let visibleCaret = snapshot.line(at: caret) == first
                    && WrappedFragment.index(at: caret, in: rows).map { index in
                        let y = CGFloat(index) * rowHeight
                        return y + rowHeight > displacement && y < displacement + (clip?.bounds.height ?? 0)
                    } == true
                longWrapAnchor = (first, oldFragment, visibleCaret ? caret : nil)
            }
            longWrapRequest?.task.cancel()
            longWrapRequest = nil
            longWrapRows.removeAll()
            installedLongWrap.removeAll()
            verticalPosition = verticalPosition.map { ($0.x, nil) }
            measuredLines.removeAll(); measuredParagraphs.removeAll()
            wrappedLines.removeAll(); wrappedParagraphEnds.removeAll()
            paragraphReveals.removeAll(); dirtyParagraphs.removeAll()
            wrapLayout = nil
            if let pending = longWrapAnchor, pending.line == first {
                longLineWindow = (first, pending.offset, 0)
                if pending.visibleCaret != nil { refreshLongLineWindow(source: snapshot) }
            }
        }
        if longWrapAnchor?.line != first { longWrapAnchor = nil }
        guard wrapsSourceLines, width >= 1, let height = EditorPresentation.units(rowHeight) else {
            if clear || !wrapsSourceLines { resizeDocument() }
            return
        }
        wrapWidth = width
        let start = max(0, first - 8)
        let viewportHeight = clip?.bounds.height ?? 0
        let forward = viewportHeight + 16 * rowHeight
        let budget = max(1, Int(ceil(viewportHeight / rowHeight))) * 2 + 48
        var changed = false
        let layout: MeasuredWrapLayout
        if let existing = wrapLayout {
            layout = existing
        } else {
            guard let fresh = MeasuredWrapLayout(source: snapshot, lineHeight: height) else { return }
            for block in presentation?.blocks ?? [] {
                guard let units = EditorPresentation.units(block.height), fresh.set(block.lines, height: units) else { return }
            }
            layout = fresh
            changed = true
        }
        var retainedLines: Set<Int> = []
        var retainedParagraphs: Set<Int> = []
        var pendingLongRows: [LongWrapInput] = []
        var precedingLongRows: [(line: Int, units: Int)] = []
        var retainedLongUnits = 0
        var materialized = false
        var visibleCodeRegion: CodeWrapRegion?
        let selection = sourceSelection
        func install(_ rows: [WrappedFragment], for lines: Range<Int>) -> Bool {
            let measuredHeight = height * UInt64(rows.count)
            if let existing = layout.row(line: lines.lowerBound), existing.is_block == 1,
               existing.first_line == lines.lowerBound, existing.end_line == lines.upperBound,
               existing.height == measuredHeight {
                return true
            }
            guard layout.set(lines, height: measuredHeight) else { return false }
            changed = true
            return true
        }
        var line = start
        while retainedLines.count + retainedParagraphs.count < budget,
              let row = layout.row(line: line), let originRow = layout.row(line: first) {
            let anchored = EditorPresentation.points(originRow.top)
                + min(displacement, max(0, EditorPresentation.points(originRow.height) - 1))
            if line > first, EditorPresentation.points(row.top) >= anchored + forward { break }
            if let rich = presentation?.row(forLine: line), rich.is_block == 1 {
                line = rich.end_line
                continue
            }
            let sourceRange = snapshot.line(line)
            if visibleCodeRegion == nil, line >= first, EditorPresentation.points(row.top) < anchored + viewportHeight,
               let region = presentation?.codeWrapRegion(at: line, source: snapshot), region.lines.count > 1,
               region.source.count > CodeWrapRegion.immediateUnitLimit {
                visibleCodeRegion = region
            }
            let isLong = (sourceRange?.count ?? 0) > EditorProseIndex.wrapUnitLimit
            if let lines = wrapParagraph(at: line), lines.count > 1 || !isLong {
                let owner = lines.lowerBound
                if retainedParagraphs.insert(owner).inserted {
                    let views = lines.flatMap { presentation?.inlineViews[$0] ?? [] }
                    let revealed = Set(views.filter { Self.revealsInline($0, selection: selection) }.map(\.id))
                    let firstMeasure = measuredParagraphs.insert(owner).inserted
                    let dirty = dirtyParagraphs.remove(owner) != nil
                    if firstMeasure || dirty || paragraphReveals[owner] != revealed {
                        if !firstMeasure, let caretLine = snapshot.line(at: caret), lines.contains(caretLine) {
                            verticalPosition = verticalPosition.map { ($0.x, nil) }
                        }
                        paragraphReveals[owner] = revealed
                        if let rows = measureParagraph(lines, source: snapshot, width: width, views: views, reuse: true),
                           rows.count > 1 || lines.count > 1 && !rows.isEmpty,
                           install(rows, for: lines) {
                            wrappedLines[owner] = rows
                            wrappedParagraphEnds[owner] = lines.upperBound
                            materialized = true
                        } else if let existing = layout.row(line: owner), existing.is_block == 1,
                                  existing.first_line == owner, existing.end_line == lines.upperBound, layout.remove(owner) {
                            wrappedParagraphEnds.removeValue(forKey: owner)
                            wrappedLines.removeValue(forKey: owner)
                            measuredLines.subtract(lines)
                            changed = true
                        }
                    }
                }
                if wrappedParagraphEnds[owner] != nil {
                    line = lines.upperBound
                    continue
                }
            }
            retainedLines.insert(line)
            let firstMeasure = measuredLines.insert(line).inserted
            if let range = sourceRange, isLong {
                if line < first {
                    if longWrapRows[line] != nil { precedingLongRows.append((line, range.count)) }
                } else if let input = longWrapInput(line: line, range: range, selection: selection) {
                    if longWrapRows[line] == nil,
                       let previous = recentLargeWraps.first(where: { $0.width == width && $0.result.input == input }) {
                        longWrapRows[line] = previous.result
                    }
                    let cached = longWrapRows[line]
                    if cached != nil { retainedLongUnits += range.count }
                    if let cached, cached.input == input {
                        if composition == nil, installedLongWrap[line] != cached.request {
                            if cached.fragments.count > 1, install(cached.fragments, for: line..<(line + 1)) {
                                wrappedLines[line] = cached.fragments
                                materialized = true
                                changed = true // Equal-height reflow can still move the source anchor.
                            } else if layout.row(line: line)?.is_block == 1, layout.remove(line) {
                                wrappedLines.removeValue(forKey: line)
                                changed = true
                            }
                            installedLongWrap[line] = cached.request
                        }
                    } else {
                        pendingLongRows.append(input)
                    }
                }
            } else if firstMeasure, presentation?.inlineViews[line] == nil {
                let rows = measureWrap(line: line, source: snapshot, width: width, reuse: true)
                if rows.count > 1, install(rows, for: line..<(line + 1)) {
                    wrappedLines[line] = rows
                    materialized = true
                }
            }
            line += 1
        }
        let expiredLines = measuredLines.subtracting(retainedLines)
        for line in expiredLines {
            longWrapGeometry.removeValue(forKey: line)
            longWrapRows.removeValue(forKey: line)
            installedLongWrap.removeValue(forKey: line)
        }
        if let cachedLine = recentLargeWraps.first?.result.input.line, !retainedLines.contains(cachedLine) {
            recentLargeWraps.removeAll()
        }
        let expiredParagraphs = measuredParagraphs.subtracting(retainedParagraphs)
        measuredLines.subtract(expiredLines)
        measuredParagraphs.subtract(expiredParagraphs)
        for owner in expiredLines.union(expiredParagraphs) where !retainedLines.contains(owner) && !retainedParagraphs.contains(owner) {
            wrappedLines.removeValue(forKey: owner)
        }
        for owner in expiredParagraphs {
            wrappedParagraphEnds.removeValue(forKey: owner)
            paragraphReveals.removeValue(forKey: owner)
        }
        if clear || !expiredLines.isEmpty || !expiredParagraphs.isEmpty {
            for key in wrapMeasurements.keys {
                let retained: Bool
                switch key {
                case let .line(line): retained = retainedLines.contains(line)
                case let .paragraph(line): retained = retainedParagraphs.contains(line)
                }
                if !retained, let measurement = wrapMeasurements.removeValue(forKey: key) {
                    wrapMeasurementUnits -= measurement.sourceUnits
                }
            }
        }
        if clear {
            longWrapGeometry = longWrapGeometry.filter { retainedLines.contains($0.key) }
        }
        dirtyParagraphs.formIntersection(retainedParagraphs)
        var workerBudget = max(Self.longWrapViewportBudget, pendingLongRows.first?.range.count ?? 0)
        var availableLongUnits = Self.largeLineWrapLimit - retainedLongUnits
        let admittedLongRows = pendingLongRows.filter { candidate in
            let newUnits = longWrapRows[candidate.line] == nil ? candidate.range.count : 0
            guard newUnits <= availableLongUnits, candidate.range.count <= workerBudget else { return false }
            availableLongUnits -= newUnits
            workerBudget -= candidate.range.count
            return true
        }
        // Reserve space for the visible rows first. Keep nearby preceding
        // rows with the remaining space so a small reverse scroll stays warm.
        for prior in precedingLongRows.reversed() {
            if prior.units <= availableLongUnits {
                availableLongUnits -= prior.units
            } else {
                longWrapRows.removeValue(forKey: prior.line)
                longWrapGeometry.removeValue(forKey: prior.line)
                installedLongWrap.removeValue(forKey: prior.line)
                wrappedLines.removeValue(forKey: prior.line)
                if recentLargeWraps.first?.result.input.line == prior.line { recentLargeWraps.removeAll() }
            }
        }
        prepareLongWrap(admittedLongRows, source: snapshot, width: width)
        prepareLargeCodeScope(visibleCodeRegion, source: snapshot)
        if materialized { needsDisplay = true }
        guard changed else { return }
        wrapLayout = layout
        resizeDocument()
        if let clip, let row = displayRow(line: first) {
            let top = EditorPresentation.points(row.top), size = EditorPresentation.points(row.height)
            // A scroll jump can land inside a measured block whose fragments
            // were evicted. The retained block height still anchors that hit.
            let translated: CGFloat
            let pendingAnchor = longLineWindow.flatMap { window in
                window.line == first && longWrapRows[first]?.fragments.isEmpty == false ? window.start : nil
            }
            let recovered = longWrapRows[first] != nil ? longWrapAnchor : nil
            if recovered != nil { longWrapAnchor = nil }
            if let oldFragment = oldFragment ?? recovered?.offset ?? pendingAnchor {
                translated = continuationOffset(line: first, caret: oldFragment)
                    + displacement.truncatingRemainder(dividingBy: rowHeight)
            } else if known?.is_block == 1 {
                translated = displacement
            } else if let offset = snapshot.line(first)?.lowerBound {
                translated = continuationOffset(line: first, caret: offset) + displacement
            } else {
                translated = displacement
            }
            var y = top + min(translated, max(0, size - 1))
            let keptCaret = recovered?.visibleCaret ?? (recovered == nil && pendingAnchor != nil ? caret : nil)
            let focusLine = keptCaret == caret ? first : fallbackCaretLine
            if let focusLine, let focusRow = displayRow(line: focusLine),
               let rows = wrappedLines[focusLine], let index = WrappedFragment.index(at: caret, in: rows) {
                // Resizing can put more rows between the old top and a caret
                // that was visible. Shift the anchor only as far as it takes
                // to keep that caret on screen.
                let caretTop = EditorPresentation.points(focusRow.top) + CGFloat(index) * rowHeight
                y = min(caretTop, max(y, caretTop + rowHeight - clip.bounds.height))
            }
            clip.scroll(to: NSPoint(x: origin.x, y: min(y, max(0, frame.height - clip.bounds.height))))
            enclosingScrollView?.reflectScrolledClipView(clip)
        }
    }

</host:copy>

Use the clipped paint rectangle to choose text rows and replacement blocks. The initial unwrapped profile
caps the text it decodes per row. This keeps a single very long logical line
bounded when the caret jumps to its tail. The native scroll view grows its
horizontal extent from visible source rows and exposes its standard scrollbar.
With wrapping enabled, an unbreakable token can overflow even if its source
fits inside the shaping window. Shift its row just enough to reveal the caret.
For an oversized row, estimate the first source column from the clip origin and
shape only a slice around that origin. Drawing, inline view placement and pointer
hit testing use the same document-space origin for the slice. Core Text measures
positions within the slice. Before it, the estimate uses the font's monospaced
advance, so variable-width text can depart from an entirely shaped row. Align the selection
fill outward to device pixels to match the reference's selection edge. Reset
the text matrix before Core Text draws so an AppKit block renderer cannot
flip the next source row.

Provider diagnostic marks bind to the installed source snapshot. AppKit
uses the same shaped ranges as its text paint when placing the underlines,
including on wrapped fragments. UIKit uses attributes in the bounded
mounted text window. Mark changes keep editing and selection in place.

<host:copy id="editor-swiftui-draw">
    public override func draw(_ dirtyRect: NSRect) {
        let paint = dirtyRect.intersection(visibleRect)
        guard !paint.isEmpty else { return }
        (sourceBackgroundColor ?? NSColor.textBackgroundColor).setFill()
        paint.fill()
        guard let context = NSGraphicsContext.current?.cgContext else { return }
        let snapshot = document.snapshot()
        let carets = peerCaretsByLine(source: snapshot)
        if wrapLayout != nil || presentation != nil {
            func paintLine(_ line: Int, at y: CGFloat, source: RustEditorSnapshot,
                           fragments: [WrappedFragment]?, peers: [(offset: Int, color: NSColor)]) {
                if let fragments {
                    visitWrappedFragments(fragments, top: y, in: paint) { fragment, top in
                        drawText(line, at: top, source: source, context: context, presentation: presentation, peers: peers, fragment: fragment)
                    }
                } else {
                    drawText(line, at: y, source: source, context: context, presentation: presentation, peers: peers)
                }
            }
            visitDisplayRows(in: paint) { row, y, height in
                if let layout = compositionLayout, row.first_line == layout.sourceLines.lowerBound {
                    layout.visitPreviewRows(in: paint) { line, top in
                        paintLine(line, at: top, source: layout.preview, fragments: layout.fragments[line], peers: [])
                    }
                } else if let presentation, presentation.matches(snapshot),
                   let rich = presentation.row(forLine: row.first_line), rich.is_block == 1 {
                    let rect = NSRect(x: visibleRect.minX + lineInset, y: y, width: blockViewportWidth, height: height)
                    NSGraphicsContext.saveGraphicsState()
                    NSBezierPath(rect: rect).addClip()
                    presentation.blocks[rich.block_index].draw?(rect)
                    NSGraphicsContext.restoreGraphicsState()
                } else {
                    let line = row.first_line
                    paintLine(line, at: y, source: snapshot, fragments: wrappedLines[line], peers: carets[line] ?? [])
                }
            }
        } else {
            let displayed = composition?.preview ?? snapshot
            let first = max(0, Int(floor(paint.minY / rowHeight)))
            let end = min(displayed.lineCount, Int(ceil(paint.maxY / rowHeight)))
            guard first < end else { return }
            for index in first..<end {
                drawText(index, at: CGFloat(index) * rowHeight, source: displayed, context: context, presentation: nil,
                         peers: composition == nil ? carets[index] ?? [] : [])
            }
        }
        if let drop = textDrop, let offset = drop.offset, editingAllowed, !isComposingText, drop.source.matches(snapshot),
           let geometry = inputGeometry(NSRange(location: offset, length: 0), source: snapshot),
           geometry.rect.intersects(paint) {
            NSColor.controlAccentColor.setFill()
            NSRect(x: geometry.rect.minX, y: geometry.rect.minY, width: 2, height: geometry.rect.height).fill()
        }
    }

    private func peerCaretsByLine(source: RustEditorSnapshot) -> [Int: [(offset: Int, color: NSColor)]] {
        #if HICKORY_EDITOR_COLLABORATION
        guard let replica = document.replica else { return [:] }
        var rows: [Int: [(offset: Int, color: NSColor)]] = [:]
        for (client, position) in peerCarets {
            guard let offset = replica.resolve(position), let line = source.line(at: offset) else { continue }
            let color = NSColor(hue: CGFloat(client % 360) / 360, saturation: 0.85, brightness: 0.8, alpha: 1)
            rows[wrapOwner(line), default: []].append((offset, color))
        }
        return rows
        #else
        return [:]
        #endif
    }

    private func drawText(
        _ index: Int, at y: CGFloat, source: RustEditorSnapshot,
        context: CGContext, presentation: EditorPresentation?, peers: [(offset: Int, color: NSColor)], fragment: WrappedFragment? = nil
    ) {
        guard let shaped = shapeText(index, source: source, presentation: presentation, fragment: fragment?.source) else { return }
        let xOrigin = shaped.xOrigin + (fragment?.indent ?? 0)
        let line = shaped.line
        if composition == nil, let occurrences, occurrences.source.matches(source) {
            for (range, write) in occurrences.marks where range.location < shaped.sourceStart + shaped.sourceLength &&
                NSMaxRange(range) > shaped.sourceStart {
                let start = shaped.displayOffset(max(range.location - shaped.sourceStart, 0))
                let finish = shaped.displayOffset(min(NSMaxRange(range) - shaped.sourceStart, shaped.sourceLength))
                guard start < finish else { continue }
                let left = CTLineGetOffsetForStringIndex(line, start, nil)
                let right = CTLineGetOffsetForStringIndex(line, finish, nil)
                NSColor.controlAccentColor.withAlphaComponent(write ? 0.28 : 0.15).setFill()
                NSRect(x: xOrigin + min(left, right), y: y, width: abs(right - left), height: rowHeight).fill()
            }
        }
        let selection = composition.map { source === $0.preview ? $0.mark : NSRange(location: 0, length: 0) } ?? sourceSelection
        let start = shaped.displayOffset(max(selection.location - shaped.sourceStart, 0))
        let finish = shaped.displayOffset(min(NSMaxRange(selection) - shaped.sourceStart, shaped.sourceLength))
        if start < finish {
            let left = CTLineGetOffsetForStringIndex(line, start, nil)
            let right = CTLineGetOffsetForStringIndex(line, finish, nil)
            let fill = NSRect(x: xOrigin + min(left, right), y: y, width: abs(right - left), height: rowHeight)
            if composition != nil {
                // Match the stock marked-text tint and the three-point Quartz contour.
                NSColor.systemYellow.withSystemEffect(.disabled).setFill()
                let highlight = NSRect(x: fill.minX, y: fill.minY, width: max(1, fill.width - 1), height: fill.height)
                context.addPath(CGPath(roundedRect: highlight, cornerWidth: 3, cornerHeight: 3, transform: nil))
                context.fillPath()
            } else {
                NSColor.unemphasizedSelectedTextBackgroundColor.setFill()
                backingAlignedRect(fill, options: .alignAllEdgesOutward).fill()
            }
        }
        for (offset, color) in peers {
            let local = offset - shaped.sourceStart
            guard local >= 0, local <= shaped.sourceLength else { continue }
            let x = CTLineGetOffsetForStringIndex(line, shaped.displayOffset(local), nil)
            color.setFill()
            backingAlignedRect(NSRect(x: xOrigin + x, y: y, width: 2, height: rowHeight), options: .alignAllEdgesOutward).fill()
        }
        context.saveGState()
        context.translateBy(x: xOrigin, y: y + baseline)
        context.scaleBy(x: 1, y: -1)
        let previousTextMatrix = context.textMatrix
        context.textMatrix = .identity
        context.textPosition = .zero
        CTLineDraw(line, context)
        context.textMatrix = previousTextMatrix
        context.restoreGState()
        // Draw below the glyphs, independently of foreground and selection colors.
        if composition == nil, let diagnosticMarks, diagnosticMarks.source.matches(source) {
            context.saveGState()
            context.setLineWidth(1)
            context.setLineDash(phase: 0, lengths: [2, 2])
            let underline = y + min(baseline + 2, rowHeight - 1)
            for (range, severity) in diagnosticMarks.marks where range.location < shaped.sourceStart + shaped.sourceLength &&
                NSMaxRange(range) > shaped.sourceStart {
                let first = shaped.displayOffset(max(range.location - shaped.sourceStart, 0))
                let last = shaped.displayOffset(min(NSMaxRange(range) - shaped.sourceStart, shaped.sourceLength))
                guard first < last else { continue }
                let left = CTLineGetOffsetForStringIndex(line, first, nil)
                let right = CTLineGetOffsetForStringIndex(line, last, nil)
                let color: NSColor = severity == 1 ? .systemRed : severity == 2 ? .systemOrange : .secondaryLabelColor
                context.setStrokeColor(color.cgColor)
                context.move(to: CGPoint(x: xOrigin + min(left, right), y: underline))
                context.addLine(to: CGPoint(x: xOrigin + max(left, right), y: underline))
                context.strokePath()
            }
            context.restoreGState()
        }
    }

    private func shapeText(_ index: Int, source: RustEditorSnapshot,
                           presentation: EditorPresentation?, fragment: Range<Int>? = nil,
                           horizontalAnchor: CGFloat? = nil) -> ShapedEditorLine? {
        guard let authored = fragment ?? source.line(index) else { return nil }
        let range: Range<Int>
        let xOrigin: CGFloat
        if fragment == nil, !wrapsSourceLines, authored.count > columnBudget {
            let anchor = horizontalAnchor ?? visibleRect.minX
            let x = max(0, anchor - viewportWidth / 2 - lineInset)
            let checkpoint = horizontalMetrics(for: index, source: source)?.checkpoint { $0.x <= x }
            let column = checkpoint?.offset ?? Int(min(x / columnAdvance, CGFloat(authored.count - 1)))
            let start = boundary(source, authored.lowerBound + column, movingBack: true)
            range = start..<authored.upperBound
            xOrigin = lineInset + (checkpoint?.x ?? CGFloat(start - authored.lowerBound) * columnAdvance)
        } else if fragment == nil, wrappedLines[index] == nil, let current = longLineWindow, current.line == index {
            let start = min(authored.upperBound, max(authored.lowerBound, current.start))
            range = boundary(source, start, movingBack: true)..<authored.upperBound
            xOrigin = lineInset - longLineShift(line: index)
        } else {
            range = authored
            xOrigin = lineInset
        }
        var text = fragment == nil ? source.prefix(of: range, limit: columnBudget) : (source.string(in: range) ?? "")
        if text.last?.isNewline == true { text.removeLast() }
        let attributes: [NSAttributedString.Key: Any] = [.font: font, .foregroundColor: sourceForegroundColor ?? NSColor.textColor]
        let styled = NSMutableAttributedString(string: text, attributes: attributes)
        if !wrapsSourceLines, fragment == nil, text.contains("\t") {
            let style = Self.unwrappedTabStyle(interval: horizontalFont.tabInterval, origin: xOrigin - lineInset,
                                               span: CGFloat(styled.length) * max(2 * font.pointSize, horizontalFont.tabInterval))
            styled.addAttribute(.paragraphStyle, value: style, range: NSRange(location: 0, length: styled.length))
        }
        let draft = composition.flatMap { source === $0.preview ? $0 : nil }
        styleText(styled, start: range.lowerBound, source: source, draft: draft, presentation: presentation)
        let sourceLength = styled.length
        let displayedRange = range.lowerBound..<(range.lowerBound + sourceLength)
        let authoredLines: [Int]
        if let draft, fragment != nil, let first = source.line(at: displayedRange.lowerBound),
           let last = source.line(at: displayedRange.upperBound) {
            authoredLines = (first...last).flatMap { draft.sourceLines(forPreviewLine: $0) }
        } else if let draft {
            authoredLines = draft.sourceLines(forPreviewLine: index)
        } else if fragment != nil, let first = source.line(at: displayedRange.lowerBound),
                  let last = source.line(at: displayedRange.upperBound) {
            authoredLines = Array(first...last)
        } else {
            authoredLines = [index]
        }
        let views = authoredLines.flatMap { presentation?.inlineViews[$0] ?? [] }.compactMap { view -> EditorInlineView? in
            if let draft {
                guard let range = draft.previewRange(forUnedited: view.range) else { return nil }
                return EditorInlineView(line: view.line, range: range, id: view.id, makeView: view.makeView)
            }
            return view
        }.filter { displayedRange.lowerBound <= $0.range.lowerBound && $0.range.upperBound <= displayedRange.upperBound }
        let (replacements, positions) = projectText(styled, sourceText: text, sourceStart: range.lowerBound,
                                                    foldEndings: fragment != nil, source: source, draft: draft, views: views,
                                                    selection: draft == nil ? sourceSelection : nil, measuring: false)
        let line = CTLineCreateWithAttributedString(styled)
        let frames = positions.map { view, start, end in
            let leading = CTLineGetOffsetForStringIndex(line, start, nil)
            let trailing = CTLineGetOffsetForStringIndex(line, end, nil)
            return (view, NSRect(x: min(leading, trailing), y: 0, width: max(1, abs(trailing - leading)), height: rowHeight))
        }
        return ShapedEditorLine(line: line, xOrigin: xOrigin, sourceStart: range.lowerBound, sourceLength: sourceLength,
                                replacements: replacements, inlineFrames: frames)
    }

    private func longLineShift(line: Int) -> CGFloat {
        guard wrappedLines[line] == nil, let current = longLineWindow, current.line == line else { return 0 }
        return current.shift
    }

    private func shapeAtOffset(_ offset: Int, line: Int, source: RustEditorSnapshot,
                               fragment: Range<Int>? = nil) -> ShapedEditorLine? {
        let visible = shapeText(line, source: source, presentation: presentation, fragment: fragment)
        if let visible, (visible.sourceStart...(visible.sourceStart + visible.sourceLength)).contains(offset) { return visible }
        guard !wrapsSourceLines, fragment == nil, let range = source.line(line) else { return visible }
        let column = offset - range.lowerBound
        let checkpoint = horizontalMetrics(for: line, source: source)?.checkpoint { $0.offset <= column }
        let estimated = lineInset + (checkpoint?.x ?? 0) + CGFloat(column - (checkpoint?.offset ?? 0)) * columnAdvance
        return shapeText(line, source: source, presentation: presentation, horizontalAnchor: estimated - viewportWidth / 2)
    }

    private func refreshLongLineWindow(source: RustEditorSnapshot) {
        let budget = columnBudget
        guard wrapsSourceLines, let line = source.line(at: caret), let range = source.line(line),
              wrappedLines[wrapOwner(line)] == nil else {
            longLineWindow = nil
            return
        }
        let previous = longLineWindow.flatMap { $0.line == line ? $0 : nil }
        let candidate = max(range.lowerBound, previous?.start ?? range.lowerBound)
        let start = caret >= candidate && caret - candidate < budget - 2 ? candidate
            : boundary(source, max(range.lowerBound, caret - budget / 2), movingBack: true)
        let shift = start == previous?.start ? previous?.shift ?? 0 : 0
        longLineWindow = (line: line, start: start, shift: shift)
        guard let shaped = shapeText(line, source: source, presentation: presentation) else { return }
        let local = min(shaped.sourceLength, max(0, caret - shaped.sourceStart))
        let x = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(local), nil)
        let width = max(0, viewportWidth - 2 * lineInset)
        let nextShift = min(x, max(shift, x - width))
        if start == range.lowerBound && nextShift == 0 {
            longLineWindow = nil
        } else {
            longLineWindow?.shift = nextShift
        }
    }

</host:copy>

Shape the first viewport immediately using the estimated line width. For an
unwrapped row with mixed glyph advances and no geometry-changing styles, measure the full row on a
worker and return numeric checkpoints. The worker keeps its Core Text layout
objects on its own queue. Screen rendering still shapes a viewport-sized slice,
using the measured origin of a checkpoint before the visible text. Bound the
number of source units measured per request. When measurements arrive, anchor the
horizontal viewport to the visible source glyph and verify the revision again.
The stock paragraph starts with a finite set of tab stops. For Hickory's
unwrapped profile, repeat that spacing and translate the stops into each
slice's local coordinates. System monospaced ASCII rows can accumulate that
same geometry without building an enormous glyph line.

<host:copy id="editor-swiftui-horizontal-metrics">
    // Core Text permits immutable font objects on multiple queues. Layout objects stay local.
    private struct HorizontalFont: @unchecked Sendable {
        let core: CTFont
        let monospaced: Bool
        let systemMonospace: Bool
        let advance: CGFloat
        let tabInterval: CGFloat
    }

    private nonisolated static func unwrappedTabStyle(interval: CGFloat, origin: CGFloat = 0, span: CGFloat = 0) -> NSParagraphStyle {
        let style = NSMutableParagraphStyle()
        style.defaultTabInterval = interval
        let phase = origin.truncatingRemainder(dividingBy: interval)
        if phase != 0 {
            let count = max(1, Int(ceil((span + phase) / interval)))
            style.tabStops = (1...count).map {
                NSTextTab(textAlignment: .left, location: CGFloat($0) * interval - phase, options: [:])
            }
        }
        return style
    }

    private struct HorizontalMetrics: Sendable {
        struct Stop: Sendable { let offset: Int; let x: CGFloat }
        let width: CGFloat
        let stops: [Stop]

        func checkpoint(before belongs: (Stop) -> Bool) -> Stop {
            var left = 0, right = stops.count
            while left < right {
                let mid = left + (right - left) / 2
                if belongs(stops[mid]) { left = mid + 1 }
                else { right = mid }
            }
            return stops[max(0, left - 1)]
        }

        nonisolated static func measure(_ text: String, font: HorizontalFont) -> Self? {
            let hasTab = text.contains("\t")
            guard hasTab || !font.monospaced || text.utf8.contains(where: { $0 >= 128 }) else { return nil }
            var attributes: [NSAttributedString.Key: Any] = [.font: font.core]
            if hasTab { attributes[.paragraphStyle] = RustEditorView.unwrappedTabStyle(interval: font.tabInterval) }
            let contents = NSAttributedString(string: text, attributes: attributes)
            let line = CTLineCreateWithAttributedString(contents)
            let width = CTLineGetTypographicBounds(line, nil, nil, nil)
            var stops: [Stop] = [.init(offset: 0, x: 0)]
            for run in CTLineGetGlyphRuns(line) as! [CTRun] {
                guard !Task.isCancelled, CTRunGetStatus(run).intersection([.rightToLeft, .nonMonotonic]).isEmpty else { return nil }
                let count = CTRunGetGlyphCount(run)
                var indices = [CFIndex](repeating: 0, count: count)
                CTRunGetStringIndices(run, CFRange(location: 0, length: 0), &indices)
                for index in indices where index >= stops[stops.count - 1].offset + 24 {
                    guard !Task.isCancelled else { return nil }
                    let x = CTLineGetOffsetForStringIndex(line, index, nil)
                    guard x >= stops[stops.count - 1].x else { return nil }
                    stops.append(.init(offset: index, x: x))
                }
            }
            if contents.length > stops[stops.count - 1].offset { stops.append(.init(offset: contents.length, x: width)) }
            return Self(width: width, stops: stops)
        }

        nonisolated static func measureMonospacedTabs(_ range: Range<Int>, source: RustEditorSnapshot, font: HorizontalFont) -> Self? {
            var end = range.upperBound
            // Logical rows may end in CRLF, CR or LF. All other bytes must be printable ASCII or tabs.
            for _ in 0..<2 where end > range.lowerBound {
                guard let last = source.string(in: (end - 1)..<end) else { return nil }
                if last == "\n" || last == "\r" { end -= 1 }
                else { break }
            }
            var position = range.lowerBound
            var offset = 0
            var x: CGFloat = 0
            var hasTab = false
            var stops: [Stop] = [.init(offset: 0, x: 0)]
            while position < end {
                let next = min(end, position + 4096)
                guard !Task.isCancelled, let text = source.string(in: position..<next) else { return nil }
                for byte in text.utf8 {
                    switch byte {
                    case 9:
                        hasTab = true
                        x = (floor(x / font.tabInterval) + 1) * font.tabInterval
                    case 32...126: x += font.advance
                    default: return nil
                    }
                    offset += 1
                    if offset.isMultiple(of: 64) { stops.append(.init(offset: offset, x: x)) }
                }
                position = next
            }
            guard hasTab else { return nil }
            if offset > stops[stops.count - 1].offset { stops.append(.init(offset: offset, x: x)) }
            return Self(width: x, stops: stops)
        }
    }

    private struct HorizontalRequest {
        let id = UUID()
        let source: RustEditorSnapshot
        let presentation: EditorPresentation?
        let lines: Range<Int>
        let minimum: Int
    }

    private func horizontalMetrics(for line: Int, source: RustEditorSnapshot) -> HorizontalMetrics? {
        guard !wrapsSourceLines, let request = horizontalRequest, request.presentation === presentation,
              request.source.matches(source) else { return nil }
        return horizontalMeasurements[line]
    }

    private func cancelHorizontalMeasurements() {
        horizontalTask?.cancel()
        horizontalTask = nil
        horizontalRequest = nil
        horizontalMeasurements.removeAll()
    }

    private func prepareHorizontalMeasurements(in source: RustEditorSnapshot, lines: Range<Int>, minimum: Int) {
        if let request = horizontalRequest, request.source.matches(source), request.presentation === presentation {
            if request.lines == lines, request.minimum == minimum { return }
            horizontalMeasurements = horizontalMeasurements.filter { lines.contains($0.key) }
            horizontalTask?.cancel()
        } else {
            cancelHorizontalMeasurements()
        }
        let request = HorizontalRequest(source: source, presentation: presentation, lines: lines, minimum: minimum)
        horizontalRequest = request
        var candidates: [(line: Int, range: Range<Int>)] = []
        var glyphBudget = 65_536, asciiBudget = 2_097_152
        for line in lines where horizontalMeasurements[line] == nil && presentation?.row(forLine: line)?.is_block != 1 {
            guard let range = source.line(line), range.count >= minimum,
                  presentation?.changesGlyphGeometry(range, line: line) != true else { continue }
            if range.count <= 32_768, range.count <= glyphBudget {
                candidates.append((line, range))
                glyphBudget -= range.count
            } else if range.count > 32_768, horizontalFont.systemMonospace, range.count <= asciiBudget {
                candidates.append((line, range))
                asciiBudget -= range.count
            }
        }
        guard !candidates.isEmpty else { return }
        let inputFont = horizontalFont
        let id = request.id
        horizontalTask = Task { [weak self, candidates] in
            guard !Task.isCancelled else { return }
            let worker = Task.detached(priority: .utility) {
                var measured: [Int: HorizontalMetrics] = [:]
                for (line, range) in candidates {
                    guard !Task.isCancelled else { return [:] as [Int: HorizontalMetrics] }
                    if range.count > 32_768 {
                        measured[line] = HorizontalMetrics.measureMonospacedTabs(range, source: source, font: inputFont)
                        continue
                    }
                    guard var text = source.string(in: range) else { continue }
                    if text.last?.isNewline == true { text.removeLast() }
                    measured[line] = HorizontalMetrics.measure(text, font: inputFont)
                }
                return measured
            }
            let measured = await withTaskCancellationHandler { await worker.value } onCancel: { worker.cancel() }
            guard !Task.isCancelled, let self, self.horizontalRequest?.id == id,
                  source.matches(self.document.snapshot()) else { return }
            self.horizontalTask = nil
            if !measured.isEmpty { self.installHorizontalMeasurements(measured, source: source) }
        }
    }

    private func installHorizontalMeasurements(_ measured: [Int: HorizontalMetrics], source: RustEditorSnapshot) {
        guard !wrapsSourceLines, let scroll = enclosingScrollView else { return }
        let clip = scroll.contentView
        let oldX = clip.bounds.minX
        let row = source.line(at: caret).flatMap { measured[$0] == nil ? nil : $0 } ?? measured.keys.min()
        var anchor: (line: Int, offset: Int, screenX: CGFloat)?
        if oldX > 0, let row, let shape = shapeText(row, source: source, presentation: presentation) {
            let hit = CTLineGetStringIndexForPosition(shape.line, CGPoint(x: oldX + lineInset - shape.xOrigin, y: 0))
            let localCaret = caret - shape.sourceStart
            let caretX = (0...shape.sourceLength).contains(localCaret)
                ? shape.xOrigin + CTLineGetOffsetForStringIndex(shape.line, localCaret, nil) : -1
            let offset = caretX >= oldX && caretX < clip.bounds.maxX ? localCaret : hit
            if offset >= 0 && offset <= shape.sourceLength {
                let x = shape.xOrigin + CTLineGetOffsetForStringIndex(shape.line, offset, nil)
                anchor = (row, shape.sourceStart + offset, x - oldX)
            }
        }
        horizontalMeasurements.merge(measured) { _, updated in updated }
        if let widestHorizontalLine, measured[widestHorizontalLine] != nil { horizontalExtent = 0 }
        resizeDocument()
        if let anchor, let shape = shapeAtOffset(anchor.offset, line: anchor.line, source: source) {
            let local = anchor.offset - shape.sourceStart
            guard (0...shape.sourceLength).contains(local) else { return }
            let x = shape.xOrigin + CTLineGetOffsetForStringIndex(shape.line, local, nil) - anchor.screenX
            let bounded = min(max(0, frame.width - clip.bounds.width), max(0, x))
            clip.scroll(to: NSPoint(x: bounded, y: clip.bounds.minY))
            scroll.reflectScrolledClipView(clip)
        }
    }
</host:copy>

Let AppKit interpret keystrokes through its responder chain. The view maintains
selection direction and sends replacements through the Rust transaction boundary.
AppKit supplies the key bindings. Both pointer and vertical keyboard input
resolve to source offsets using the shaped row, including indentation and
inline replacements.

For a plain NSView, AppKit can turn Command-arrow into an ordinary movement
selector before the view sees its modifiers. Observe those line-edge shortcuts
at the application boundary, only while a Rust editor is first responder.

Let AppKit animate the insertion indicator. Its frame comes from the same Core
Text row and fragment that draw and hit-test the editor. Only the key window's
focused, editable insertion point is visible. Coalesce focus, scroll and layout
updates so ordinary repainting can leave AppKit's blink cycle alone.
Create the native indicator only when that point first becomes visible.
Inactive editors and read-only startup previews can display their source
without loading AppKit's caret resources.

<host:copy id="editor-swiftui-insertion-indicator">
    /// Refresh focus decoration when the host's edit guard changes externally.
    public func refreshEditingAppearance() {
        if composition != nil, !editingAllowed { discardComposition() }
        scheduleInsertionIndicator()
    }

    public override func becomeFirstResponder() -> Bool {
        let accepted = super.becomeFirstResponder()
        if accepted { scheduleInsertionIndicator() }
        return accepted
    }

    public override func resignFirstResponder() -> Bool {
        let resigned = super.resignFirstResponder()
        if resigned {
            unmarkText()
            insertionIndicator?.displayMode = .hidden
        }
        return resigned
    }

    @objc private func insertionFocusChanged(_ notification: Notification) {
        scheduleInsertionIndicator()
    }

    private func scheduleInsertionIndicator() {
        guard !insertionUpdatePending else { return }
        insertionUpdatePending = true
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.insertionUpdatePending = false
            self.updateInsertionIndicator()
        }
    }

    private func updateInsertionIndicator() {
        guard composition == nil, let window, window.isKeyWindow, window.firstResponder === self,
              anchor == caret, editingAllowed, let frame = insertionFrame(), frame.intersects(visibleRect) else {
            insertionIndicator?.displayMode = .hidden
            return
        }
        let indicator: EditorInsertionIndicator
        if let mounted = insertionIndicator {
            indicator = mounted
        } else {
            indicator = EditorInsertionIndicator(frame: frame)
            indicator.displayMode = .hidden
            indicator.automaticModeOptions = []
            indicator.setAccessibilityElement(false)
            addSubview(indicator)
            insertionIndicator = indicator
        }
        if indicator.frame != frame { indicator.frame = frame }
        if indicator.displayMode != .automatic { indicator.displayMode = .automatic }
    }

    private func insertionFrame() -> NSRect? {
        let source = document.snapshot()
        guard let row = source.line(at: caret), presentation?.row(forLine: row)?.is_block != 1 else { return nil }
        let geometry = displayRow(line: row)
        let top = geometry.map { EditorPresentation.points($0.top) } ?? CGFloat(row) * rowHeight
        let height = geometry.map { EditorPresentation.points($0.height) } ?? rowHeight
        let viewport = visibleRect
        // A distant jump preserves the caret. Skip shaping it, or rebuilding
        // an evicted wrapped paragraph, when its entire row is out of view.
        guard top <= viewport.maxY + 1, top + height >= viewport.minY - 1 else { return nil }
        let dy = caretRowOffset(line: row)
        guard top + dy <= viewport.maxY + 1, top + dy + rowHeight >= viewport.minY - 1 else { return nil }
        let fragment = wrappedLines[wrapOwner(row)].flatMap { fragments -> WrappedFragment? in
            let index = Int(dy / rowHeight)
            return fragments.indices.contains(index) ? fragments[index] : nil
        }
        guard let shaped = shapeText(row, source: source, presentation: presentation, fragment: fragment?.source) else { return nil }
        let local = caret - shaped.sourceStart
        guard local >= 0, local <= shaped.sourceLength || fragment != nil else { return nil }
        let x = shaped.xOrigin + (fragment?.indent ?? 0)
            + CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(min(local, shaped.sourceLength)), nil)
        return backingAlignedRect(NSRect(x: x, y: top + dy, width: 2, height: rowHeight), options: .alignAllEdgesNearest)
    }
</host:copy>

For a double- or triple-click drag, keep the original word or paragraph as
the anchor and snap the moving end to the same unit. Reversing direction
switches which edge of the original range anchors the selection. The
snapshot check prevents a concurrent edit from reusing obsolete offsets.
Word selection uses the glyph under the pointer. Clicks on either side of
an insertion edge can give the same caret offset while selecting different
words. Compare the order of the glyph edges in the text run to choose the
character for AppKit's word lookup. A bidirectional boundary can give the
same source offset two visual positions, so an ambiguous edge keeps the
ordinary insertion-based selection.
The end of a wrapped row and the start of the next can share an insertion
offset. Whitespace consumed at a break has no ink on either row. A click
beyond the last glyph uses the next row's start in source and keeps the
clicked row as the caret's visual position. Painting, scrolling, vertical
movement and collapsed input geometry use that position when it still
belongs to the caret's row.
Shift-click keeps the farther edge of an existing selection. During the
same drag, crossing that edge selects back to the original press. Dragging
back across the edge restores it as the anchor. A keyboard extension keeps
its own anchor.
Right-click and Control-click present AppKit's contextual menu. Preserve
an existing selection when the click is inside it. Otherwise prepare the
word under the pointer. Each clipboard item goes through the editor's
existing guard when AppKit validates it and again when invoked.
Register the I-beam over the visible text surface while leaving mounted
controls free to supply their own cursor rectangles. An inline preview
waiting on measurement still belongs to the text surface. Recompute
registrations after viewport changes and when mounted geometry changes.
An incoming AppKit text drag proposes a copy onto an exact source
revision. Advertise the operation and draw an insertion marker without
changing selection. When the drop arrives, check the same revision,
current permission and text representation before submitting one guarded
edit. Select the inserted text as NSTextView does.
Start an outgoing drag only from an existing selection. The drag owns an
immutable snapshot and provides plain text when the destination asks for
it. A move in this editor uses one batch to remove and insert that source.
The session's end callback only retires drag state.

<host:copy id="editor-swiftui-input">
    private struct PointerSelection {
        let source: RustEditorSnapshot
        let range: Range<Int>
        let paragraph: Bool
    }

    private var pointerGesture: PointerSelection?
    private var pointerExtension: (source: RustEditorSnapshot, press: Int, fixed: Int)?

    private struct PendingTextDrag {
        let source: RustEditorSnapshot
        let selection: NSRange
        let hit: TextHit
        let point: NSPoint
        let timestamp: TimeInterval
    }

    private final class DraggedText: NSObject, NSPasteboardItemDataProvider {
        let source: RustEditorSnapshot
        let range: Range<Int>

        init(source: RustEditorSnapshot, range: Range<Int>) {
            self.source = source
            self.range = range
        }

        func pasteboard(_ pasteboard: NSPasteboard?, item: NSPasteboardItem, provideDataForType type: NSPasteboard.PasteboardType) {
            if type == .string, let text = source.string(in: range) { item.setString(text, forType: type) }
        }
    }

    private var pendingTextDrag: PendingTextDrag?
    private var draggedText: DraggedText?

    package func stageSelectedTextDrag() -> NSPasteboardItem? {
        let selection = sourceSelection
        guard !isComposingText, selection.length > 0 else { return nil }
        let provider = DraggedText(source: document.snapshot(), range: selection.location..<NSMaxRange(selection))
        let item = NSPasteboardItem()
        guard item.setDataProvider(provider, forTypes: [.string]) else { return nil }
        draggedText = provider
        return item
    }

    public func draggingSession(_ session: NSDraggingSession, sourceOperationMaskFor context: NSDraggingContext) -> NSDragOperation {
        guard let draggedText, context == .withinApplication, editingAllowed,
              draggedText.source.matches(document.snapshot()) else { return .copy }
        return [.copy, .move]
    }

    public func draggingSession(_ session: NSDraggingSession, endedAt screenPoint: NSPoint, operation: NSDragOperation) {
        draggedText = nil
        textDrop = nil
    }

    private struct TextDrop {
        let source: RustEditorSnapshot
        let sequence: Int
        var offset: Int?
    }

    private var textDrop: TextDrop? {
        didSet {
            if oldValue?.offset != textDrop?.offset || oldValue?.sequence != textDrop?.sequence { needsDisplay = true }
        }
    }

    public override func draggingEntered(_ sender: any NSDraggingInfo) -> NSDragOperation {
        textDrop = nil
        guard acceptsTextDrop(sender) else { return [] }
        let offset = textDropOffset(sender)
        textDrop = TextDrop(source: document.snapshot(), sequence: sender.draggingSequenceNumber, offset: offset)
        return offset == nil ? [] : textDropOperation(sender)
    }

    public override func draggingUpdated(_ sender: any NSDraggingInfo) -> NSDragOperation {
        guard currentTextDrop(sender) else {
            textDrop = nil
            return []
        }
        let offset = textDropOffset(sender)
        if textDrop?.offset != offset { textDrop?.offset = offset }
        return offset == nil ? [] : textDropOperation(sender)
    }

    public override func draggingExited(_ sender: (any NSDraggingInfo)?) { textDrop = nil }

    public override func prepareForDragOperation(_ sender: any NSDraggingInfo) -> Bool {
        currentTextDrop(sender) && textDropOffset(sender) != nil
    }

    public override func performDragOperation(_ sender: any NSDraggingInfo) -> Bool {
        defer { textDrop = nil }
        guard let drop = textDrop, currentTextDrop(sender), let offset = textDropOffset(sender) else { return false }
        if textDropOperation(sender) == .move, let draggedText {
            guard draggedText.source.matches(drop.source),
                  let text = draggedText.source.string(in: draggedText.range) else { return false }
            let range = draggedText.range
            let insertion = EditorReplacement(range: offset..<offset, text: text)
            let removal = EditorReplacement(range: range, text: "")
            let edits = offset < range.lowerBound ? [insertion, removal] : [removal, insertion]
            let destination = offset < range.lowerBound ? offset : offset - range.count
            return replaceBatch(edits, in: drop.source, selection: NSRange(location: destination, length: range.count))
        }
        guard let text = sender.draggingPasteboard.string(forType: .string), !text.isEmpty else { return false }
        let selection = NSRange(location: offset, length: text.utf16.count)
        return applySourceInput(offset..<offset, in: drop.source, text: text, selection: selection,
                                undoSelection: NSRange(location: offset, length: 0))
    }

    private func currentTextDrop(_ sender: any NSDraggingInfo) -> Bool {
        guard let drop = textDrop, drop.sequence == sender.draggingSequenceNumber else { return false }
        return acceptsTextDrop(sender) && drop.source.matches(document.snapshot())
    }

    private func acceptsTextDrop(_ sender: any NSDraggingInfo) -> Bool {
        guard editingAllowed, !isComposingText, let window, sender.draggingDestinationWindow === window,
              !textDropOperation(sender).isEmpty,
              sender.draggingPasteboard.availableType(from: [.string]) != nil else { return false }
        if sender.draggingSource as? RustEditorView === self {
            return draggedText?.source.matches(document.snapshot()) == true
        }
        return true
    }

    private func textDropOperation(_ sender: any NSDraggingInfo) -> NSDragOperation {
        let allowed = sender.draggingSourceOperationMask
        if draggedText != nil, sender.draggingSource as? RustEditorView === self, allowed.contains(.move) { return .move }
        return allowed.contains(.copy) ? .copy : []
    }

    private func textDropOffset(_ sender: any NSDraggingInfo) -> Int? {
        let point = convert(sender.draggingLocation, from: nil)
        guard visibleRect.contains(point), !blockViews.values.contains(where: {
            !$0.isHidden && $0.alphaValue > 0 && $0.frame.contains(point)
        }) else { return nil }
        let offset = sourceOffset(at: point)
        if textDropOperation(sender) == .move, let range = draggedText?.range,
           (range.lowerBound...range.upperBound).contains(offset) { return nil }
        return offset
    }

    private struct TextHit {
        let offset: Int
        var wordOffset: Int? = nil
        var fragment: Int? = nil
    }

    public override func resetCursorRects() {
        for region in textCursorRegions() { addCursorRect(region, cursor: .iBeam) }
    }

    package func textCursorRegions() -> [NSRect] {
        let viewport = visibleRect
        guard !viewport.isEmpty else { return [] }
        var regions = [viewport]
        for view in blockViews.values where !view.isHidden && view.alphaValue > 0 {
            regions = regions.flatMap { region in
                let hole = region.intersection(view.frame)
                guard !hole.isEmpty else { return [region] }
                return [
                    NSRect(x: region.minX, y: region.minY, width: region.width, height: hole.minY - region.minY),
                    NSRect(x: region.minX, y: hole.maxY, width: region.width, height: region.maxY - hole.maxY),
                    NSRect(x: region.minX, y: hole.minY, width: hole.minX - region.minX, height: hole.height),
                    NSRect(x: hole.maxX, y: hole.minY, width: region.maxX - hole.maxX, height: hole.height),
                ].filter { !$0.isEmpty }
            }
        }
        return regions
    }

    public override func mouseDown(with event: NSEvent) {
        pointerGesture = nil
        pointerExtension = nil
        pendingTextDrag = nil
        if event.modifierFlags.intersection([.control, .option, .command, .shift]) == .control {
            showSourceMenu(for: event)
            return
        }
        let point = convert(event.locationInWindow, from: nil)
        if !isComposingText, event.modifierFlags.intersection([.control, .option, .command, .shift]) == .command,
           let followSourceLink, visibleRect.contains(point) {
            let hit = sourceHit(at: point, word: true)
            let offset = hit.wordOffset ?? hit.offset
            let snapshot = document.snapshot()
            if offset < snapshot.length {
                let end = boundary(snapshot, offset + 1, movingBack: false)
                let range = NSRange(location: offset, length: end - offset)
                if let glyph = inputGeometry(range, source: snapshot),
                   glyph.range.length > 0, glyph.rect.contains(point),
                   followSourceLink(NSRange(location: offset, length: 0)) { return }
            }
        }
        window?.makeFirstResponder(self)
        unmarkText()
        let extending = event.modifierFlags.contains(.shift)
        let hit = sourceHit(at: point, word: !extending && event.clickCount == 2)
        if extending, anchor != caret {
            let lower = min(anchor, caret)
            let upper = max(anchor, caret)
            anchor = hit.offset - lower < upper - hit.offset ? upper : lower
            pointerExtension = (document.snapshot(), hit.offset, anchor)
        }
        if event.clickCount == 1, event.modifierFlags.intersection([.control, .option, .command, .shift]).isEmpty,
           NSLocationInRange(hit.offset, sourceSelection) {
            pendingTextDrag = PendingTextDrag(source: document.snapshot(), selection: sourceSelection, hit: hit,
                                             point: event.locationInWindow, timestamp: event.timestamp)
            return
        }
        if !extending, event.clickCount >= 2 {
            let source = document.snapshot()
            let paragraph = event.clickCount >= 3
            if let range = pointerSelection(at: hit, paragraph: paragraph, source: source),
               setSelection(NSRange(location: range.lowerBound, length: range.count), reveal: false) {
                pointerGesture = PointerSelection(source: source, range: range, paragraph: paragraph)
                return
            }
        }
        selectPointer(hit, extending: extending)
    }

    private func selectPointer(_ hit: TextHit, extending: Bool = false) {
        select(hit.offset, extending: extending, vertical: hit.fragment.map { (nil, $0) })
    }

    private func pointerSelection(at hit: TextHit, paragraph: Bool, source: RustEditorSnapshot) -> Range<Int>? {
        let offset = hit.offset
        guard let index = source.line(at: offset), let line = source.line(index) else { return nil }
        if paragraph { return line }
        let wordOffset = hit.wordOffset ?? offset
        guard line.contains(wordOffset) else { return nil }
        // Ask AppKit to choose a word from a bounded slice around the hit.
        // At a clipped edge, continue using the editor's streamed word navigation.
        let reach = 4_096
        let lower = boundary(source, max(line.lowerBound, offset - reach), movingBack: true)
        let upper = boundary(source, offset + min(reach, line.upperBound - offset), movingBack: false)
        guard let text = source.string(in: lower..<upper) else { return nil }
        let word = NSAttributedString(string: text).doubleClick(at: wordOffset - lower)
        let start = word.location == 0 && lower > line.lowerBound
            ? wordBoundary(from: offset, backward: true, source: source) : lower + word.location
        let end = NSMaxRange(word) == upper - lower && upper < line.upperBound
            ? wordBoundary(from: offset, backward: false, source: source) : lower + NSMaxRange(word)
        return start..<end
    }

    public override func mouseDragged(with event: NSEvent) {
        if let pending = pendingTextDrag {
            let point = event.locationInWindow
            guard hypot(point.x - pending.point.x, point.y - pending.point.y) >= 3 else { return }
            pendingTextDrag = nil
            guard pending.source.matches(document.snapshot()), sourceSelection == pending.selection else { return }
            if event.timestamp - pending.timestamp >= 0.15, let item = stageSelectedTextDrag() {
                let image = NSImage(systemSymbolName: "doc.text", accessibilityDescription: "Selected text")
                let drag = NSDraggingItem(pasteboardWriter: item)
                let point = convert(event.locationInWindow, from: nil)
                let size = image?.size ?? NSSize(width: 16, height: 16)
                drag.setDraggingFrame(NSRect(origin: point, size: size), contents: image)
                beginDraggingSession(with: [drag], event: event, source: self)
                return
            }
            selectPointer(pending.hit)
        }
        autoscroll(with: event)
        let hit = sourceHit(at: convert(event.locationInWindow, from: nil), word: pointerGesture?.paragraph == false)
        if let extensionGesture = pointerExtension {
            guard extensionGesture.source.matches(document.snapshot()) else { return }
            let crossed = extensionGesture.press < extensionGesture.fixed
                ? hit.offset > extensionGesture.fixed : hit.offset < extensionGesture.fixed
            anchor = crossed ? extensionGesture.press : extensionGesture.fixed
            selectPointer(hit, extending: true)
            return
        }
        guard let gesture = pointerGesture else {
            selectPointer(hit, extending: true)
            return
        }
        let source = document.snapshot()
        guard gesture.source.matches(source) else { return }
        let target = pointerSelection(at: hit, paragraph: gesture.paragraph, source: source) ?? (hit.offset..<hit.offset)
        if hit.offset < gesture.range.lowerBound {
            anchor = gesture.range.upperBound
            select(min(target.lowerBound, gesture.range.lowerBound), extending: true, reveal: false)
        } else {
            anchor = gesture.range.lowerBound
            select(max(target.upperBound, gesture.range.upperBound), extending: true, reveal: false)
        }
    }

    public override func mouseUp(with event: NSEvent) {
        if let pending = pendingTextDrag, pending.source.matches(document.snapshot()), sourceSelection == pending.selection {
            selectPointer(pending.hit)
        }
        pendingTextDrag = nil
        pointerGesture = nil
        pointerExtension = nil
        super.mouseUp(with: event)
    }

    public override func rightMouseDown(with event: NSEvent) {
        pointerGesture = nil
        pointerExtension = nil
        pendingTextDrag = nil
        showSourceMenu(for: event)
    }

    private func showSourceMenu(for event: NSEvent) {
        window?.makeFirstResponder(self)
        guard let contextual = menu(for: event) else { return }
        NSMenu.popUpContextMenu(contextual, with: event, for: self)
    }

    public override func menu(for event: NSEvent) -> NSMenu? {
        if let supplied = super.menu(for: event) { return supplied }
        if !isComposingText, event.type == .rightMouseDown || event.modifierFlags.contains(.control) {
            let hit = sourceHit(at: convert(event.locationInWindow, from: nil), word: true)
            let selected = sourceSelection
            let glyph = hit.wordOffset ?? hit.offset
            if !NSLocationInRange(glyph, selected) {
                let range = pointerSelection(at: hit, paragraph: false, source: document.snapshot())
                    ?? (hit.offset..<hit.offset)
                _ = setSelection(NSRange(location: range.lowerBound, length: range.count), reveal: false)
            }
        }
        let contextual = NSMenu()
        let commands: [(String, Selector)] = [
            ("Cut", #selector(cut(_:))), ("Copy", #selector(copy(_:))), ("Paste", #selector(paste(_:))),
            ("Paste and Match Style", #selector(pasteAsPlainText(_:))),
        ]
        for (title, action) in commands {
            let item = NSMenuItem(title: title, action: action, keyEquivalent: "")
            item.target = self
            item.isEnabled = validateUserInterfaceItem(item)
            contextual.addItem(item)
        }
        return contextual
    }

    private func sourceOffset(at point: NSPoint) -> Int {
        sourceHit(at: point).offset
    }

    private func sourceHit(at point: NSPoint, word: Bool = false) -> TextHit {
        let snapshot = document.snapshot()
        let y = max(0, point.y)
        let row = displayRow(y: y)
        let index = row?.first_line ?? Int(y / rowHeight)
        guard index < snapshot.lineCount else { return TextHit(offset: snapshot.length) }
        if presentation?.row(forLine: index)?.is_block == 1 {
            return TextHit(offset: snapshot.line(index)?.lowerBound ?? caret)
        }
        if let row, let fragments = wrappedLines[index] {
            let visual = fragmentIndex(at: y, top: EditorPresentation.points(row.top), count: fragments.count)
            let next = visual + 1 < fragments.count ? fragments[visual + 1].source.lowerBound : nil
            var hit = sourceHit(x: point.x, line: index, fragment: fragments[visual], source: snapshot,
                                word: word, nextFragmentStart: next)
            hit.fragment = visual
            return hit
        }
        return sourceHit(x: point.x, line: index, fragment: nil, source: snapshot, word: word)
    }

    private func fragmentIndex(at y: CGFloat, top: CGFloat, count: Int) -> Int {
        min(count - 1, Int(max(0, y - top) / rowHeight))
    }

    private func sourceOffset(x: CGFloat, line index: Int, fragment: WrappedFragment?, source: RustEditorSnapshot) -> Int {
        sourceHit(x: x, line: index, fragment: fragment, source: source, word: false).offset
    }

    private func sourceHit(x: CGFloat, line index: Int, fragment: WrappedFragment?, source: RustEditorSnapshot,
                           word: Bool, nextFragmentStart: Int? = nil) -> TextHit {
        guard let shaped = shapeText(index, source: source, presentation: presentation, fragment: fragment?.source) else {
            return TextHit(offset: caret)
        }
        let textX = x - shaped.xOrigin - (fragment?.indent ?? 0)
        let fragmentX = fragment == nil ? textX : max(0, textX)
        let hit = CTLineGetStringIndexForPosition(shaped.line, CGPoint(x: fragmentX, y: 0))
        let offset = hit == kCFNotFound ? shaped.sourceStart + shaped.sourceLength : shaped.sourceOffset(hit)
        let insertion = boundary(source, offset, movingBack: true)
        if !word, let nextFragmentStart, insertion == shaped.sourceStart + shaped.sourceLength,
           insertion > shaped.sourceStart {
            let end = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(shaped.sourceLength), nil)
            let previous = boundary(source, insertion - 1, movingBack: true)
            let prior = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(previous - shaped.sourceStart), nil)
            if prior <= end ? textX >= end : textX <= end { return TextHit(offset: nextFragmentStart) }
        }
        guard word, hit > 0, insertion > shaped.sourceStart else { return TextHit(offset: insertion) }
        var alternate: CGFloat = 0
        let edge = CTLineGetOffsetForStringIndex(shaped.line, hit, &alternate)
        guard edge == alternate else { return TextHit(offset: insertion) }
        let previous = boundary(source, insertion - 1, movingBack: true)
        let previousIndex = shaped.displayOffset(previous - shaped.sourceStart)
        let previousEdge = CTLineGetOffsetForStringIndex(shaped.line, previousIndex, &alternate)
        guard previousEdge == alternate, previousEdge != edge else { return TextHit(offset: insertion) }
        let overPrevious = previousEdge < edge ? fragmentX < edge : fragmentX > edge
        return TextHit(offset: insertion, wordOffset: overPrevious ? previous : insertion)
    }

    public override func keyDown(with event: NSEvent) {
        if !handleEditorShortcut(event) { interpretKeyEvents([event]) }
    }

    private func handleEditorShortcut(_ event: NSEvent) -> Bool {
        guard composition == nil else { return false }
        let modifiers = event.modifierFlags.intersection([.command, .control, .option, .shift])
        if modifiers == .command || modifiers == [.command, .shift] {
            let key = event.charactersIgnoringModifiers
            if modifiers == [.command, .shift], key == "\r", followSourceLink?(sourceSelection) == true { return true }
            if usesReplicaUndo, key?.lowercased() == "z" {
                _ = replayUndo(redo: modifiers.contains(.shift))
                return true
            }
            if key == "\u{F702}" || key == "\u{F703}" {
                moveToLineEdge(end: key == "\u{F703}", extending: modifiers.contains(.shift))
                return true
            }
        }
        return false
    }

    public override func insertText(_ insertString: Any) {
        insertText(insertString, replacementRange: NSRange(location: NSNotFound, length: 0))
    }

    public override func doCommand(by selector: Selector) {
        if !isComposingText, handleInputCommand?(selector) == true { return }
        super.doCommand(by: selector)
    }

    public override func cancelOperation(_ sender: Any?) {
        if composition == nil { super.cancelOperation(sender); return }
        discardComposition()
    }

    public override func insertNewline(_ sender: Any?) { replaceSelection(with: "\n") }

    public override func moveLeft(_ sender: Any?) {
        select(sourceSelection.length > 0 ? sourceSelection.location : adjacent(before: true))
    }

    public override func moveRight(_ sender: Any?) {
        select(sourceSelection.length > 0 ? NSMaxRange(sourceSelection) : adjacent(before: false))
    }

    public override func moveRightAndModifySelection(_ sender: Any?) {
        select(adjacent(before: false), extending: true)
    }

    public override func moveLeftAndModifySelection(_ sender: Any?) {
        select(adjacent(before: true), extending: true)
    }

    public override func moveToBeginningOfLine(_ sender: Any?) { moveToLineEdge(end: false, extending: false) }
    public override func moveToEndOfLine(_ sender: Any?) { moveToLineEdge(end: true, extending: false) }
    public override func moveToBeginningOfLineAndModifySelection(_ sender: Any?) { moveToLineEdge(end: false, extending: true) }
    public override func moveToEndOfLineAndModifySelection(_ sender: Any?) { moveToLineEdge(end: true, extending: true) }
    public override func moveToLeftEndOfLine(_ sender: Any?) { moveToBeginningOfLine(sender) }
    public override func moveToRightEndOfLine(_ sender: Any?) { moveToEndOfLine(sender) }
    public override func moveToLeftEndOfLineAndModifySelection(_ sender: Any?) { moveToBeginningOfLineAndModifySelection(sender) }
    public override func moveToRightEndOfLineAndModifySelection(_ sender: Any?) { moveToEndOfLineAndModifySelection(sender) }

    private func moveToLineEdge(end: Bool, extending: Bool) {
        let source = document.snapshot()
        guard let line = source.line(at: caret), let range = source.line(line) else { return }
        if let rows = wrapFragments(at: line) {
            let index = Int(caretRowOffset(line: line) / rowHeight)
            if rows.indices.contains(index) {
                let fragment = rows[index]
                select(end ? fragment.source.upperBound : fragment.source.lowerBound, extending: extending,
                       vertical: (x: nil, fragment: index))
                return
            }
        }
        let tailStart = boundary(source, max(range.lowerBound, range.upperBound - 2), movingBack: true)
        let ending = source.string(in: tailStart..<range.upperBound)?.last
        let stop = range.upperBound - (ending.flatMap { $0.isNewline ? $0.utf16.count : nil } ?? 0)
        select(end ? stop : range.lowerBound, extending: extending)
    }

</host:copy>

Keep the input method's marked text on a private rope revision. AppKit can
replace the active mark or name a different document range. Expand the source
span to cover both so the entire composition can become one guarded source
edit. Document observers, undo history and room peers only receive that edit.
Give AppKit candidate placement from the same shaped text used to display the
mark. Replace the affected source rows with a private layout that accounts for
newlines and wrapping. The underlying layout remains authoritative outside that
interval. One height difference moves subsequent rows, even when a large
selection spans many lines. Only a bounded set of draft lines near the input
selection and the boundaries is measured. Styles and inline views use the
unchanged spans on either side of the edit. Cancel a pending mark when its
authoritative source changes.

When the mark stays within one authored line of a folded paragraph, measure
the paragraph on the draft snapshot. The paint, candidate rectangle, pointer
and accessibility queries share those visual rows. Map untouched inline
widgets to draft offsets so they follow the composition without remounting.

Host pairing has a separate entry point for committed typing and
Backspace. The general source edit callback also accepts paste, drop,
and IME commits. Keeping that callback independent lets those operations
retain their literal text and existing history.

<host:copy id="editor-swiftui-composition">
    private struct CompositionLayout {
        let preview: RustEditorSnapshot
        let width: CGFloat
        let presentation: EditorPresentation?
        let baseWrap: MeasuredWrapLayout?
        let baseWrapRevision: UInt64?
        let sourceLines: Range<Int>
        let previewLines: Range<Int>
        let foldedParagraph: Range<Int>?
        let displayedRow: HickEditorLayoutRow
        let previewOrigin: CGFloat
        let heightDelta: CGFloat
        let geometry: WrappedLayout
        let fragments: [Int: [WrappedFragment]]

        var top: CGFloat { EditorPresentation.points(displayedRow.top) }
        var bottom: CGFloat { top + EditorPresentation.points(displayedRow.height) }

        func previewTop(for row: HickEditorLayoutRow) -> CGFloat {
            top + EditorPresentation.points(row.top) - previewOrigin
        }

        func previewRow(at y: CGFloat) -> HickEditorLayoutRow? {
            guard y >= top, y < bottom else { return nil }
            return EditorPresentation.units(y - top + previewOrigin).flatMap { geometry.row(y: $0) }
        }

        func visitPreviewRows(in rect: NSRect, _ body: (Int, CGFloat) -> Void) {
            var y = max(top, rect.minY)
            let end = min(bottom, rect.maxY)
            while y < end, let row = previewRow(at: y) {
                let start = previewTop(for: row)
                body(row.first_line, start)
                y = start + EditorPresentation.points(row.height)
            }
        }
    }

    private struct MarkedComposition {
        let base: RustEditorSnapshot
        let preview: RustEditorSnapshot
        let sourceRange: Range<Int>
        let previewRange: Range<Int>
        let mark: NSRange
        let selection: NSRange

        var offsetDelta: Int { previewRange.count - sourceRange.count }
        var lineDelta: Int { preview.lineCount - base.lineCount }

        func sourceLines(forPreviewLine line: Int) -> [Int] {
            guard let range = preview.line(line) else { return [] }
            var lines: [Int] = []
            if range.lowerBound < previewRange.lowerBound, let leading = base.line(at: range.lowerBound) { lines.append(leading) }
            if range.upperBound > previewRange.upperBound,
               let trailing = base.line(at: max(range.lowerBound, previewRange.upperBound) - offsetDelta), trailing != lines.last {
                lines.append(trailing)
            }
            return lines
        }

        func previewRange(forUnedited range: Range<Int>) -> Range<Int>? {
            if range.upperBound <= sourceRange.lowerBound { return range }
            guard range.lowerBound >= sourceRange.upperBound else { return nil }
            return (range.lowerBound + offsetDelta)..<(range.upperBound + offsetDelta)
        }

        func visitUneditedSpans(start: Int, length: Int, _ visit: (Int, Int, Int) -> Void) {
            let end = start + length
            let leading = min(end, previewRange.lowerBound) - start
            if leading > 0 { visit(start, leading, 0) }
            let trailing = max(start, previewRange.upperBound)
            if trailing < end { visit(trailing - offsetDelta, end - trailing, trailing - start) }
        }

        func style(_ text: NSMutableAttributedString, start: Int, presentation: EditorPresentation) {
            visitUneditedSpans(start: start, length: text.length) {
                presentation.style(text, sourceStart: $0, length: $1, destination: $2)
            }
        }

        func replacing(_ range: Range<Int>, with text: String, selected: NSRange) -> Self? {
            guard let next = preview.replacing(range, with: text) else { return nil }
            let lower = min(range.lowerBound, previewRange.lowerBound)
            let upper = max(range.upperBound, previewRange.upperBound)
            let span = lower..<(upper + sourceRange.count - previewRange.count)
            let width = text.utf16.count
            let nextRange = lower..<(upper - range.count + width)
            let mark = NSRange(location: range.lowerBound, length: width)
            let start = selected.location == NSNotFound ? width : min(max(0, selected.location), width)
            let end = min(width - start, max(0, selected.length))
            let selection = NSRange(location: mark.location + start, length: end)
            guard next.line(at: selection.location) != nil, next.line(at: NSMaxRange(selection)) != nil else { return nil }
            return Self(base: base, preview: next, sourceRange: span, previewRange: nextRange,
                        mark: mark, selection: selection)
        }
    }

    private func refreshCompositionLayout() {
        guard let draft = composition else { compositionLayout = nil; return }
        let width = wrapsSourceLines ? wrapWidth : 0
        if let existing = compositionLayout, existing.preview === draft.preview, existing.width == width,
           existing.presentation === presentation, existing.baseWrap === wrapLayout,
           existing.baseWrapRevision == wrapLayout?.revision { return }
        compositionLayout = makeCompositionLayout(draft, width: width)
    }

    private func makeCompositionLayout(_ draft: MarkedComposition, width: CGFloat) -> CompositionLayout? {
        guard let first = draft.base.line(at: draft.sourceRange.lowerBound), let last = draft.base.line(at: draft.sourceRange.upperBound),
              let sourceFirst = sourceLayoutRow(line: first), let sourceLast = sourceLayoutRow(line: last),
              let units = EditorPresentation.units(rowHeight) else { return nil }
        let sourceLines = sourceFirst.first_line..<sourceLast.end_line
        let previewEnd = sourceLines.upperBound + draft.lineDelta
        guard sourceLines.lowerBound < previewEnd, previewEnd <= draft.preview.lineCount else { return nil }
        let previewLines = sourceLines.lowerBound..<previewEnd

        var fragments: [Int: [WrappedFragment]] = [:]
        var foldedParagraph: Range<Int>?
        if width > 0, first == last, draft.lineDelta == 0,
           draft.preview.line(at: draft.previewRange.lowerBound) == draft.preview.line(at: draft.previewRange.upperBound),
           sourceLines.count > 1, wrapParagraph(at: first) == sourceLines {
            let views = sourceLines.flatMap { presentation?.inlineViews[$0] ?? [] }.compactMap { view -> EditorInlineView? in
                guard let range = draft.previewRange(forUnedited: view.range) else { return nil }
                return EditorInlineView(line: view.line, range: range, id: view.id, makeView: view.makeView)
            }
            if let rows = measureParagraph(previewLines, source: draft.preview, width: width, views: views, draft: draft),
               !rows.isEmpty {
                fragments[previewLines.lowerBound] = rows
                foldedParagraph = previewLines
            }
        }
        if foldedParagraph == nil, width > 0, let active = draft.preview.line(at: draft.selection.location) {
            var nearby = Set<Int>()
            for line in [previewLines.lowerBound, active, previewLines.upperBound - 1] {
                nearby.formUnion(max(line - 8, previewLines.lowerBound)..<min(line + 9, previewLines.upperBound))
            }
            for line in nearby where draft.sourceLines(forPreviewLine: line).allSatisfy({ presentation?.inlineViews[$0] == nil }) {
                let rows = measureWrap(line: line, source: draft.preview, width: width, draft: draft)
                if rows.count > 1 { fragments[line] = rows }
            }
        }
        let blocks = fragments.sorted { $0.key < $1.key }.map { line, rows in
            HickEditorBlock(first_line: line, end_line: foldedParagraph?.upperBound ?? line + 1,
                            height: units * UInt64(rows.count))
        }
        guard let handle = blocks.withUnsafeBufferPointer({ hick_editor_layout_open(draft.preview.handle, units, $0.baseAddress, $0.count) }) else { return nil }
        let geometry = WrappedLayout(handle)
        guard let start = geometry.row(line: previewLines.lowerBound), let end = geometry.row(line: previewLines.upperBound - 1) else { return nil }
        let height = end.top + end.height - start.top
        let previousHeight = sourceLast.top + sourceLast.height - sourceFirst.top
        let row = HickEditorLayoutRow(first_line: sourceLines.lowerBound, end_line: sourceLines.upperBound,
                                      top: sourceFirst.top, height: height, block_index: 0, is_block: 0)
        return CompositionLayout(preview: draft.preview, width: width, presentation: presentation,
                                 baseWrap: wrapLayout, baseWrapRevision: wrapLayout?.revision,
                                 sourceLines: sourceLines, previewLines: previewLines, foldedParagraph: foldedParagraph,
                                 displayedRow: row,
                                 previewOrigin: EditorPresentation.points(start.top),
                                 heightDelta: EditorPresentation.points(height) - EditorPresentation.points(previousHeight),
                                 geometry: geometry, fragments: fragments)
    }

    private func adjustedForComposition(_ source: HickEditorLayoutRow) -> HickEditorLayoutRow {
        guard let draft = compositionLayout, source.first_line >= draft.sourceLines.lowerBound else { return source }
        if draft.sourceLines.contains(source.first_line) { return draft.displayedRow }
        var row = source
        row.top = EditorPresentation.units(max(0, EditorPresentation.points(row.top) + draft.heightDelta)) ?? row.top
        return row
    }

    private func inputFragments(line: Int) -> [WrappedFragment]? {
        if let layout = compositionLayout, layout.previewLines.contains(line) {
            return layout.geometry.row(line: line).flatMap { layout.fragments[$0.first_line] }
        }
        guard let fragments = wrapFragments(at: authoredLine(forInputLine: line)) else { return nil }
        guard let draft = composition else { return fragments }
        let mapped = fragments.compactMap { fragment in
            draft.previewRange(forUnedited: fragment.source).map { WrappedFragment(source: $0, indent: fragment.indent) }
        }
        return mapped.isEmpty ? nil : mapped
    }

    private func authoredLine(forInputLine line: Int) -> Int {
        if let layout = compositionLayout, let draft = composition, line >= layout.previewLines.upperBound { return line - draft.lineDelta }
        return line
    }

    private func topOfInputLine(_ line: Int) -> CGFloat {
        if let layout = compositionLayout, layout.previewLines.contains(line), let row = layout.geometry.row(line: line) {
            return layout.previewTop(for: row)
        }
        return displayRow(line: authoredLine(forInputLine: line)).map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
    }

    private var inputSnapshot: RustEditorSnapshot { composition?.preview ?? document.snapshot() }

    public var isComposingText: Bool { composition != nil }
    public func selectedRange() -> NSRange { composition?.selection ?? sourceSelection }
    public func hasMarkedText() -> Bool { composition.map { $0.mark.length > 0 } ?? false }
    public func markedRange() -> NSRange {
        guard let mark = composition?.mark, mark.length > 0 else { return NSRange(location: NSNotFound, length: 0) }
        return mark
    }
    public func validAttributesForMarkedText() -> [NSAttributedString.Key] { [] }

    private func inputText(_ value: Any) -> String? {
        (value as? NSAttributedString)?.string ?? value as? String
    }

    private func inputRange(_ range: NSRange, in source: RustEditorSnapshot) -> Range<Int>? {
        guard range.location >= 0, range.location <= source.length, range.length >= 0,
              range.length <= source.length - range.location, source.line(at: range.location) != nil,
              source.line(at: NSMaxRange(range)) != nil else { return nil }
        return range.location..<NSMaxRange(range)
    }

    private func replacementRange(_ requested: NSRange, in source: RustEditorSnapshot) -> Range<Int>? {
        inputRange(requested.location == NSNotFound ? composition?.mark ?? sourceSelection : requested, in: source)
    }

    public func setMarkedText(_ value: Any, selectedRange selected: NSRange, replacementRange requested: NSRange) {
        let preview = inputSnapshot
        guard editingAllowed, let text = inputText(value), let range = replacementRange(requested, in: preview) else { return }
        guard composition != nil || !text.isEmpty || !range.isEmpty else { return }
        let start = range.lowerBound..<range.lowerBound
        let draft = composition ?? MarkedComposition(base: preview, preview: preview, sourceRange: start,
                                                       previewRange: start, mark: sourceSelection, selection: sourceSelection)
        guard let changed = draft.replacing(range, with: text, selected: selected) else { return }
        composition = changed
        resizeDocument()
        if let rect = inputGeometry(changed.selection, source: changed.preview)?.rect {
            if !wrapsSourceLines { reserveHorizontalCaret(rect) }
            scrollToVisible(rect)
        }
        updateBlockViews()
        scheduleAccessibilityUpdate(textChanged: true)
    }

    public func insertText(_ value: Any, replacementRange requested: NSRange) {
        let preview = inputSnapshot
        guard editingAllowed, let text = inputText(value), let range = replacementRange(requested, in: preview) else { return }
        guard let draft = composition else {
            let selection = sourceSelection
            if range == selection.location..<NSMaxRange(selection),
               handleTypedSourceInput?(text) == true { return }
            applySourceInput(range, in: preview, text: text)
            return
        }
        let end = NSRange(location: text.utf16.count, length: 0)
        guard let committed = draft.replacing(range, with: text, selected: end) else { return }
        commitComposition(committed)
    }

    public func unmarkText() {
        if let composition { commitComposition(composition) }
    }

    private func discardComposition(notifyInputMethod: Bool = true) {
        guard composition != nil else { return }
        composition = nil
        compositionLayout = nil
        resizeDocument()
        if notifyInputMethod { inputContext?.discardMarkedText() }
        updateBlockViews()
        scheduleAccessibilityUpdate(textChanged: true)
        inputContext?.invalidateCharacterCoordinates()
    }

    private func commitComposition(_ draft: MarkedComposition) {
        discardComposition(notifyInputMethod: false)
        guard editingAllowed, let text = draft.preview.string(in: draft.previewRange) else { return }
        applySourceInput(draft.sourceRange, in: draft.base, text: text, selection: draft.selection,
                         undoSelection: NSRange(location: draft.sourceRange.upperBound, length: 0))
    }

    public func attributedSubstring(forProposedRange requested: NSRange, actualRange: NSRangePointer?) -> NSAttributedString? {
        let source = inputSnapshot
        guard requested.location >= 0, requested.location <= source.length, requested.length >= 0 else { return nil }
        let start = boundary(source, requested.location, movingBack: true)
        let cap = min(requested.length, 8192, source.length - requested.location)
        let end = boundary(source, requested.location + cap, movingBack: false)
        guard let text = source.string(in: start..<end) else { return nil }
        actualRange?.pointee = NSRange(location: start, length: end - start)
        return NSAttributedString(string: text, attributes: [.font: font])
    }

    public func firstRect(forCharacterRange range: NSRange, actualRange: NSRangePointer?) -> NSRect {
        guard let window, let result = inputGeometry(range, source: inputSnapshot) else { return .zero }
        actualRange?.pointee = result.range
        return window.convertToScreen(convert(result.rect, to: nil))
    }

    public func characterIndex(for point: NSPoint) -> Int {
        guard let window else { return NSNotFound }
        let local = convert(window.convertPoint(fromScreen: point), from: nil)
        guard let draft = composition else { return sourceOffset(at: local) }
        let row = inputLine(at: local.y)
        guard let range = draft.preview.line(row) else { return draft.preview.length }
        if compositionLayout?.previewLines.contains(row) != true,
           presentation?.row(forLine: authoredLine(forInputLine: row))?.is_block == 1 { return range.lowerBound }
        let fragment = inputFragments(line: row).flatMap { rows in
            rows[fragmentIndex(at: local.y, top: topOfInputLine(row), count: rows.count)]
        }
        return sourceOffset(x: local.x, line: row, fragment: fragment, source: draft.preview)
    }

    private func inputLine(at y: CGFloat) -> Int {
        if let layout = compositionLayout, let projected = layout.previewRow(at: y) { return projected.first_line }
        if let displayed = displayRow(y: y) {
            let afterDraft = compositionLayout.map { displayed.first_line >= $0.sourceLines.upperBound } ?? false
            return displayed.first_line + (afterDraft ? composition?.lineDelta ?? 0 : 0)
        }
        return max(0, Int(y / rowHeight))
    }

    private func inputGeometry(_ requested: NSRange, source: RustEditorSnapshot) -> (rect: NSRect, range: NSRange)? {
        guard let range = inputRange(requested, in: source), let row = source.line(at: range.lowerBound) else { return nil }
        let fragments = inputFragments(line: row)
        let preferred = composition == nil && range.isEmpty && range.lowerBound == caret ? verticalPosition?.fragment : nil
        let fragment = fragments.flatMap { WrappedFragment.index(at: range.lowerBound, in: $0, preferred: preferred) }
        let wrapped = fragment.flatMap { fragments?[$0] }
        guard let shaped = shapeAtOffset(range.lowerBound, line: row, source: source, fragment: wrapped?.source) else { return nil }
        let local = range.lowerBound - shaped.sourceStart
        guard local >= 0, local <= shaped.sourceLength || range.isEmpty && wrapped != nil else { return nil }
        let start = min(local, shaped.sourceLength)
        let end = min(range.upperBound - shaped.sourceStart, shaped.sourceLength)
        let left = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(start), nil)
        let right = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(end), nil)
        let x = shaped.xOrigin + (wrapped?.indent ?? 0) + min(left, right)
        let top = topOfInputLine(row)
        let rect = NSRect(x: x, y: top + CGFloat(fragment ?? 0) * rowHeight,
                          width: max(1, abs(right - left)), height: rowHeight)
        return (rect, NSRange(location: range.lowerBound, length: end - start))
    }
</host:copy>

Expose the mounted editor as an AppKit text area. Range queries read an immutable
snapshot and share the geometry already used by pointer and input-method clients.
Text replacement uses the same write guard and undo path as keyboard input.
Coalesce accessibility notifications so a source edit and its new selection
reach an assistive client together. During composition the local accessibility
client can read the displayed draft. The draft remains outside shared source.

<host:copy id="editor-swiftui-accessibility">
    public override func isAccessibilityElement() -> Bool { true }
    public override func accessibilityRole() -> NSAccessibility.Role? { .textArea }
    public override func isAccessibilityFocused() -> Bool {
        window?.isKeyWindow == true && window?.firstResponder === self
    }
    public override func setAccessibilityFocused(_ focused: Bool) {
        if focused { window?.makeFirstResponder(self) }
        else if window?.firstResponder === self { window?.makeFirstResponder(nil) }
    }

    public override func accessibilityValue() -> Any? {
        // A client explicitly requesting AXValue gets the full string. Routine range queries use slices.
        let source = inputSnapshot
        return source.string(in: 0..<source.length)
    }

    public override func accessibilityNumberOfCharacters() -> Int { inputSnapshot.length }
    public override func accessibilitySelectedTextRange() -> NSRange { selectedRange() }
    public override func accessibilitySelectedTextRanges() -> [NSValue]? { [NSValue(range: selectedRange())] }
    public override func accessibilitySelectedText() -> String? { accessibilityString(for: selectedRange()) }

    public override func accessibilityString(for range: NSRange) -> String? {
        let source = inputSnapshot
        return inputRange(range, in: source).flatMap { source.string(in: $0) }
    }

    private func styleText(_ text: NSMutableAttributedString, start: Int, source: RustEditorSnapshot,
                           draft: MarkedComposition?, presentation: EditorPresentation?) {
        let layer = foreground.flatMap { $0.styles.source.matches(draft?.base ?? source) ? $0 : nil }
        let authored = authoredRanges.flatMap { $0.source.matches(draft?.base ?? source) ? $0.ranges : nil } ?? []
        guard presentation != nil || layer != nil || !authored.isEmpty else { return }
        func apply(_ start: Int, _ length: Int, _ destination: Int) {
            presentation?.style(text, sourceStart: start, length: length, destination: destination)
            if let layer {
                layer.styles.visitStyles(start: start, length: length, destination: destination) {
                    text.addAttribute(.foregroundColor, value: layer.palette[$0], range: $1)
                }
            }
            for range in authored where range.lowerBound < start + length && start < range.upperBound {
                let from = max(range.lowerBound, start), to = min(range.upperBound, start + length)
                let target = NSRange(location: destination + from - start, length: to - from)
                var colors: [(NSRange, NSColor)] = []
                text.enumerateAttribute(.foregroundColor, in: target) { value, part, _ in
                    if let color = value as? NSColor { colors.append((part, color)) }
                }
                for (part, color) in colors {
                    text.addAttribute(.foregroundColor, value: color.withAlphaComponent(color.alphaComponent * 0.76), range: part)
                }
            }
        }
        if let draft { draft.visitUneditedSpans(start: start, length: text.length, apply) }
        else { apply(start, text.length, 0) }
    }

    public override func accessibilityAttributedString(for range: NSRange) -> NSAttributedString? {
        let source = inputSnapshot
        guard let offsets = inputRange(range, in: source), let value = source.string(in: offsets) else { return nil }
        let attributed = NSMutableAttributedString(string: value, attributes: [.font: font, .foregroundColor: sourceForegroundColor ?? NSColor.textColor])
        styleText(attributed, start: offsets.lowerBound, source: source, draft: composition, presentation: presentation)
        return attributed
    }

    public override func accessibilityLine(for index: Int) -> Int {
        let source = inputSnapshot
        guard index >= 0, index <= source.length,
              let line = source.line(at: boundary(source, index, movingBack: true)) else { return NSNotFound }
        if index == source.length, source.line(line)?.isEmpty == true, line > 0 { return line - 1 }
        return line
    }

    public override func accessibilityRange(forLine line: Int) -> NSRange {
        let source = inputSnapshot
        guard line >= 0, let range = source.line(line), !range.isEmpty else { return NSRange() }
        return NSRange(location: range.lowerBound, length: range.count)
    }

    public override func accessibilityInsertionPointLineNumber() -> Int {
        let selected = selectedRange()
        return selected.length == 0 ? accessibilityLine(for: selected.location) : NSNotFound
    }

    public override func accessibilityRange(for index: Int) -> NSRange {
        let source = inputSnapshot
        guard index >= 0, index < source.length else { return NSRange() }
        let start = boundary(source, max(0, index - 128), movingBack: true)
        let end = boundary(source, index + min(128, source.length - index), movingBack: false)
        guard let text = source.string(in: start..<end) else { return NSRange() }
        let characters = text as NSString
        let sequence = characters.rangeOfComposedCharacterSequence(at: index - start)
        if (sequence.location == 0 && start != 0) || (NSMaxRange(sequence) == end - start && end != source.length) {
            return NSRange()
        }
        return NSRange(location: start + sequence.location, length: sequence.length)
    }

    public override func accessibilityRange(for point: NSPoint) -> NSRange {
        guard let window, visibleRect.contains(convert(window.convertPoint(fromScreen: point), from: nil)) else { return NSRange() }
        let offset = characterIndex(for: point)
        let insertion = firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
        if insertion.minY <= point.y && point.y <= insertion.maxY && point.x < insertion.minX && offset > 0 {
            return accessibilityRange(for: offset - 1)
        }
        return accessibilityRange(for: offset)
    }

    public override func isAccessibilitySelectorAllowed(_ selector: Selector) -> Bool {
        switch selector {
        case #selector(setAccessibilityValue(_:)), #selector(setAccessibilitySelectedText(_:)):
            return editingAllowed && !isComposingText
        case #selector(setAccessibilitySelectedTextRange(_:)), #selector(setAccessibilitySelectedTextRanges(_:)):
            return !isComposingText
        default: return super.isAccessibilitySelectorAllowed(selector)
        }
    }

    public override func setAccessibilityValue(_ value: Any?) {
        guard editingAllowed, !isComposingText, let text = value as? String else { return }
        let source = document.snapshot()
        _ = replace(0..<source.length, in: source, with: text)
    }

    public override func setAccessibilitySelectedText(_ value: String?) {
        guard editingAllowed, !isComposingText, let value else { return }
        replaceSelection(with: value)
    }

    public override func setAccessibilitySelectedTextRange(_ range: NSRange) {
        guard !isComposingText else { return }
        _ = setSelection(range)
    }

    public override func setAccessibilitySelectedTextRanges(_ ranges: [NSValue]?) {
        guard let ranges, ranges.count == 1, let value = ranges.first,
              String(cString: value.objCType) == String(cString: NSValue(range: NSRange()).objCType) else { return }
        setAccessibilitySelectedTextRange(value.rangeValue)
    }

    private struct AccessibleRow {
        let line: Int
        let range: Range<Int>
        let top: CGFloat
        let height: CGFloat
        let fragment: WrappedFragment?
        let isBlock: Bool
    }

    private func visitAccessibleRows(in source: RustEditorSnapshot, _ visit: (AccessibleRow) -> Void) {
        let viewport = visibleRect
        guard !viewport.isEmpty else { return }
        var y = viewport.minY
        while y < viewport.maxY {
            if wrapLayout != nil || presentation != nil, displayRow(y: y) == nil { break }
            let line = inputLine(at: y)
            guard let authored = source.line(line) else { break }
            let top = topOfInputLine(line)
            let row: AccessibleRow
            if compositionLayout?.previewLines.contains(line) != true,
               let projected = presentation?.row(forLine: authoredLine(forInputLine: line)), projected.is_block == 1 {
                let endLine = line + projected.end_line - projected.first_line - 1
                guard let last = source.line(endLine) else { break }
                row = AccessibleRow(line: line, range: authored.lowerBound..<last.upperBound, top: top,
                                    height: EditorPresentation.points(projected.height), fragment: nil, isBlock: true)
            } else if let fragments = inputFragments(line: line) {
                let index = fragmentIndex(at: y, top: top, count: fragments.count)
                let fragment = fragments[index]
                let owner = wrapOwner(authoredLine(forInputLine: line))
                let paragraphEnd: Int?
                if let layout = compositionLayout, layout.previewLines.contains(line) {
                    paragraphEnd = layout.foldedParagraph.flatMap { source.line($0.upperBound - 1)?.upperBound }
                } else {
                    paragraphEnd = wrappedParagraphEnds[owner].flatMap { source.line(line + $0 - owner - 1)?.upperBound }
                }
                let stop = index + 1 == fragments.count ? (paragraphEnd ?? authored.upperBound) : fragments[index + 1].source.lowerBound
                row = AccessibleRow(line: line, range: fragment.source.lowerBound..<stop,
                                    top: top + CGFloat(index) * rowHeight, height: rowHeight, fragment: fragment, isBlock: false)
            } else {
                row = AccessibleRow(line: line, range: authored, top: top, height: rowHeight, fragment: nil, isBlock: false)
            }
            let next = row.top + row.height
            guard next > y else { break }
            visit(row)
            y = next
        }
    }

    private func accessibleHorizontalRange(of row: AccessibleRow, in source: RustEditorSnapshot) -> Range<Int> {
        guard !row.isBlock, !wrapsSourceLines, frame.width > visibleRect.width else { return row.range }
        let left = sourceOffset(x: visibleRect.minX, line: row.line, fragment: row.fragment, source: source)
        let right = sourceOffset(x: visibleRect.maxX, line: row.line, fragment: row.fragment, source: source)
        let start = max(row.range.lowerBound, min(left, right))
        var end = min(row.range.upperBound, max(left, right))
        if start < end && end == contentEnd(of: row.range, in: source) { end = row.range.upperBound }
        return start < end ? start..<end : row.range.lowerBound..<row.range.lowerBound
    }

    public override func accessibilityVisibleCharacterRange() -> NSRange {
        let source = inputSnapshot
        var first: Int?, last = 0
        visitAccessibleRows(in: source) { row in
            let exposed = accessibleHorizontalRange(of: row, in: source)
            guard !exposed.isEmpty else { return }
            first = first ?? exposed.lowerBound
            last = exposed.upperBound
        }
        guard let first else { return NSRange() }
        return NSRange(location: first, length: last - first)
    }

    public override func accessibilityFrame(for requested: NSRange) -> NSRect {
        let source = inputSnapshot
        guard let window, let range = inputRange(requested, in: source) else { return .zero }
        if range.isEmpty {
            let rect = inputGeometry(requested, source: source)?.rect ?? .zero
            return rect.intersects(visibleRect) ? window.convertToScreen(convert(rect, to: nil)) : .zero
        }
        var union = NSRect.null
        visitAccessibleRows(in: source) { row in
            let exposed = accessibleHorizontalRange(of: row, in: source)
            let start = max(range.lowerBound, exposed.lowerBound)
            let end = min(range.upperBound, exposed.upperBound)
            guard start < end else { return }
            let rightEdge = visibleRect.maxX - lineInset
            let rect: NSRect
            if row.isBlock {
                rect = NSRect(x: visibleRect.minX + lineInset, y: row.top,
                              width: max(0, visibleRect.width - 2 * lineInset), height: row.height)
            } else {
                let endOfGlyphs = row.fragment?.source.upperBound ?? contentEnd(of: row.range, in: source)
                let first = min(start, endOfGlyphs)
                let last = min(end, endOfGlyphs)
                guard var frame = inputGeometry(NSRange(location: first, length: last - first), source: source)?.rect else { return }
                if end > endOfGlyphs { frame.size.width = max(frame.width, rightEdge - frame.minX) }
                rect = frame
            }
            let visible = rect.intersection(visibleRect)
            if !visible.isEmpty { union = union.union(visible) }
        }
        guard !union.isNull else { return .zero }
        return window.convertToScreen(convert(union, to: nil))
    }

    private func scheduleAccessibilityUpdate(textChanged: Bool = false) {
        accessibilityValueChanged = accessibilityValueChanged || textChanged
        guard !accessibilityUpdatePending else { return }
        accessibilityUpdatePending = true
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.accessibilityUpdatePending = false
            let textChanged = self.accessibilityValueChanged
            self.accessibilityValueChanged = false
            guard self.window != nil else { return }
            if textChanged { NSAccessibility.post(element: self, notification: .valueChanged) }
            let selection = self.selectedRange()
            if self.lastAccessibilitySelection != selection {
                self.lastAccessibilitySelection = selection
                NSAccessibility.post(element: self, notification: .selectedTextChanged)
            }
        }
    }
</host:copy>

AppKit word movement searches past punctuation and line breaks. Use Foundation's
word boundaries on overlapping snapshot slices so an ordinary Option-arrow
only reads a small part of a huge document. An unmodified selection moves from
the edge facing the movement direction. When a Shift-Option move goes past the
selection's anchor, AppKit holds the previous active edge.

<host:copy id="editor-swiftui-word-movement">
    public override func moveWordLeft(_ sender: Any?) {
        moveByWord(backward: true, extending: false)
    }

    public override func moveWordRight(_ sender: Any?) {
        moveByWord(backward: false, extending: false)
    }

    public override func moveWordLeftAndModifySelection(_ sender: Any?) {
        moveByWord(backward: true, extending: true)
    }

    public override func moveWordRightAndModifySelection(_ sender: Any?) {
        moveByWord(backward: false, extending: true)
    }

    private func moveByWord(backward: Bool, extending: Bool) {
        let start = extending ? caret : backward ? sourceSelection.location : NSMaxRange(sourceSelection)
        let target = wordBoundary(from: start, backward: backward, source: document.snapshot())
        if extending, backward ? target < anchor && anchor < caret : caret < anchor && anchor < target {
            anchor = caret
        }
        select(target, extending: extending)
    }

    private func wordBoundary(from origin: Int, backward: Bool, source: RustEditorSnapshot) -> Int {
        // Keep context around each seam and ignore boundaries inferred near the seam.
        let reach = 4096, overlap = 64
        let options: NSString.EnumerationOptions = backward
            ? [.byWords, .reverse, .substringNotRequired] : [.byWords, .substringNotRequired]
        let length = source.length
        let limit = backward ? 0 : length
        var cursor = origin
        while cursor != limit {
            let lower = boundary(source, cursor - min(cursor, backward ? reach : overlap), movingBack: true)
            let upper = boundary(source, cursor + min(length - cursor, backward ? overlap : reach), movingBack: false)
            guard let text = source.string(in: lower..<upper) else { return origin }
            var target: Int?
            (text as NSString).enumerateSubstrings(in: NSRange(location: 0, length: upper - lower), options: options) {
                _, word, _, stop in
                let edge = lower + (backward ? word.location : NSMaxRange(word))
                guard backward ? edge < cursor : edge > cursor else { return }
                target = edge
                stop.pointee = true
            }
            let finalWindow = backward ? lower == 0 : upper == length
            if let target, finalWindow || (backward ? target > lower + overlap / 2 : target < upper - overlap / 2) {
                return target
            }
            if finalWindow { break }
            cursor = backward ? lower + overlap : upper - overlap
        }
        return limit
    }
</host:copy>

For code wrapping, keep a Rust break index for the nearby contiguous code
region in the current presentation. A selected line inherits open comments
and strings from earlier lines in that region. Scan larger regions on one
worker per view, using the retained Rust snapshot directly. While the scan
runs, the viewport can keep displaying and wrapping authored lines. Publish
the index only for the request, presentation and revision that started it,
then use the existing source anchor to reflow visible rows.
Rich inline replacements keep their existing isolated-line layout.
Core Text measures glyphs from the displayed line. The Rust window also
includes the authored line ending, so give that suffix zero width and
preserve the source offsets. Detached long-row measurement shares the
immutable index and publishes only against the current source revision.

Keep the shaped horizontal position across short rows and document edges. A
wrapped row can share its endpoint with the next row, so retain the destination
fragment for the next vertical move. Skip projected blocks so a keyboard move
can cross a table or display equation without revealing its source.

<host:copy id="editor-swiftui-vertical-movement">
    public override func moveUp(_ sender: Any?) { moveVertically(up: true, extending: false) }
    public override func moveDown(_ sender: Any?) { moveVertically(up: false, extending: false) }
    public override func moveUpAndModifySelection(_ sender: Any?) { moveVertically(up: true, extending: true) }
    public override func moveDownAndModifySelection(_ sender: Any?) { moveVertically(up: false, extending: true) }

    private func moveVertically(up: Bool, extending: Bool) {
        let source = document.snapshot()
        let start = extending ? caret : up ? sourceSelection.location : NSMaxRange(sourceSelection)
        guard let line = source.line(at: start) else { return }
        let fragments = wrapFragments(at: line)
        let previous = start == caret ? verticalPosition?.fragment : nil
        let index = fragments.map { WrappedFragment.index(at: start, in: $0, preferred: previous) ?? 0 }
        let fragment = index.flatMap { fragments?[$0] }
        let rememberedX = verticalPosition?.x
        var x = rememberedX ?? lineInset
        if rememberedX == nil, let shaped = shapeAtOffset(start, line: line, source: source, fragment: fragment?.source) {
            let local = min(shaped.sourceLength, max(0, start - shaped.sourceStart))
            x = shaped.xOrigin + (fragment?.indent ?? 0)
                + CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(local), nil)
        }
        let top = displayRow(line: line).map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
        var y = top + (CGFloat(index ?? 0) + (up ? -0.5 : 1.5)) * rowHeight
        while y >= 0 {
            let row = displayRow(y: y)
            if row == nil, wrapLayout != nil || presentation != nil { break }
            let next = row?.first_line ?? Int(y / rowHeight)
            guard next < source.lineCount else { break }
            if let block = presentation?.row(forLine: next), block.is_block == 1 {
                let edge = up ? block.top : block.top + block.height
                y = EditorPresentation.points(edge) + (up ? -0.5 : 0.5) * rowHeight
                continue
            }
            let nextFragments = wrapFragments(at: next)
            let nextIndex = row.flatMap { row in
                nextFragments.map { fragmentIndex(at: y, top: EditorPresentation.points(row.top), count: $0.count) }
            }
            let target = sourceOffset(x: x, line: next, fragment: nextIndex.flatMap { nextFragments?[$0] }, source: source)
            select(target, extending: extending, vertical: (x, nextIndex))
            return
        }
        select(up ? 0 : source.length, extending: extending, vertical: (x, nil))
    }
</host:copy>

Register the standard AppKit edit actions so menu items follow the focused
editor. Copy reads the exact source selection, including authored line endings.
Cut checks editing authority and writes the selection before removing it. Paste
passes plain text through the existing guarded replacement and undo path. Select
All uses the snapshot length and can select a large file without reading it.

<host:copy id="editor-swiftui-edit-actions">
    private var pasteboard: NSPasteboard { privatePasteboard ?? .general }

    private var editingAllowed: Bool {
        #if HICKORY_EDITOR_COLLABORATION
        guard roomAllowsEditing else { return false }
        #endif
        return isEditable && permitsEdit?() != false
    }

    public func validateUserInterfaceItem(_ item: any NSValidatedUserInterfaceItem) -> Bool {
        switch item.action {
        case #selector(undo(_:)): return canReplayUndo(redo: false)
        case #selector(redo(_:)): return canReplayUndo(redo: true)
        case #selector(copy(_:)): return !isComposingText && sourceSelection.length > 0
        case #selector(cut(_:)): return !isComposingText && sourceSelection.length > 0 && editingAllowed
        case #selector(paste(_:)), #selector(pasteAsPlainText(_:)):
            return editingAllowed && pasteboard.availableType(from: [.string]) != nil
        case #selector(selectAll(_:)): return document.snapshot().length > 0
        default: return true
        }
    }

    public func canReplayUndo(redo: Bool) -> Bool {
        guard editingAllowed, !isComposingText else { return false }
        #if HICKORY_EDITOR_COLLABORATION
        if let replica = document.replica, replica.usesLocalHistory {
            return !document.hasSavedPreview && replica.canReplayHistory(undo: !redo)
        }
        #endif
        return redo ? undoManager?.canRedo == true : undoManager?.canUndo == true
    }

    @discardableResult
    public func replayUndo(redo: Bool) -> Bool {
        guard canReplayUndo(redo: redo) else { return false }
        #if HICKORY_EDITOR_COLLABORATION
        if let replica = document.replica, replica.usesLocalHistory {
            var packet: Data?
            let result = applyReplicaChange(replica) {
                guard let update = replica.replayHistory(undo: !redo) else { return -1 }
                guard !update.isEmpty else { return 0 }
                packet = update
                return 1
            }
            guard result > 0, let packet else { return false }
            didEdit?(document.snapshot(), sourceSelection)
            didProduceUpdate?(packet)
            roomSelectionChanged?()
            return true
        }
        #endif
        if redo { undoManager?.redo() } else { undoManager?.undo() }
        return true
    }

    @objc public func undo(_ sender: Any?) { _ = replayUndo(redo: false) }
    @objc public func redo(_ sender: Any?) { _ = replayUndo(redo: true) }

    public override func selectAll(_ sender: Any?) {
        _ = setSelection(NSRange(location: 0, length: document.snapshot().length), reveal: false)
    }

    @objc public func copy(_ sender: Any?) {
        let range = sourceSelection
        guard !isComposingText, range.length > 0,
              let text = document.snapshot().string(in: range.location..<NSMaxRange(range)) else { return }
        _ = writeClipboard(text, to: pasteboard)
    }

    @objc public func cut(_ sender: Any?) {
        let range = sourceSelection
        guard !isComposingText, range.length > 0 else { return }
        let source = document.snapshot()
        let cut = range.location..<NSMaxRange(range)
        guard editingAllowed, let text = source.string(in: cut), writeClipboard(text, to: pasteboard) else { return }
        applySourceInput(cut, in: source, text: "")
    }

    @objc public func paste(_ sender: Any?) {
        guard editingAllowed, let text = pasteboard.string(forType: .string), !text.isEmpty else { return }
        replaceSelection(with: text)
    }

    @objc private func pasteAsPlainText(_ sender: Any?) { paste(sender) }

    private func writeClipboard(_ text: String, to board: NSPasteboard) -> Bool {
        board.clearContents()
        return board.setString(text, forType: .string)
    }

    public override func deleteBackward(_ sender: Any?) {
        if editingAllowed, !isComposingText, handleTypedSourceInput?(nil) == true { return }
        deleteAdjacent(before: true)
    }
    public override func deleteForward(_ sender: Any?) { deleteAdjacent(before: false) }

    private func deleteAdjacent(before: Bool) {
        guard sourceSelection.length == 0 else { replaceSelection(with: ""); return }
        let endpoint = adjacent(before: before)
        applySourceInput(min(endpoint, caret)..<max(endpoint, caret), in: document.snapshot(), text: "")
    }
</host:copy>

Apply mutations through revision-checked Rust replacements so keyboard edits
and undo publish the same source and selection to the host.
For an edit inside an authored line, or an insertion starting with a letter
at its beginning, index the previously visible paragraph groups against the
new snapshot. A letter at the beginning keeps the line from acquiring a
Markdown block marker there. The provisional index preserves paragraph
flow without carrying forward old styles or interactive previews. A current
presentation replaces it, and an edit to line endings clears it.
If the paragraph scrolls out of the viewport, a native caret geometry query
can still remeasure its visual rows from the current index without moving the
viewport or adding entries to the visible fragment cache.

<host:copy id="editor-swiftui-mutations">
    private func select(_ offset: Int, extending: Bool = false, vertical: (x: CGFloat?, fragment: Int?)? = nil,
                        reveal: Bool = true) {
        discardComposition()
        verticalPosition = vertical
        caret = offset
        if !extending { anchor = caret }
        if reveal { revealCaret() } else { needsDisplay = true }
        updateBlockViews()
        scheduleAccessibilityUpdate()
        didSelect?(sourceSelection)
        #if HICKORY_EDITOR_COLLABORATION
        roomSelectionChanged?()
        #endif
    }

    private func revealCaret() {
        if presentation?.paragraphInlineIDs.isEmpty == false { refreshWrap() }
        let source = document.snapshot()
        if let row = source.line(at: caret) {
            var top = CGFloat(row) * rowHeight
            if let projected = displayRow(line: row) {
                if presentation?.row(forLine: row)?.is_block == 1 {
                    presentation = nil
                    resizeDocument()
                    didRevealProjectedSource?()
                } else {
                    top = EditorPresentation.points(projected.top) + caretRowOffset(line: row)
                }
            }
            refreshLongLineWindow(source: source)
            scrollToVisible(NSRect(x: visibleRect.minX, y: top, width: 1, height: rowHeight))
            if wrapsSourceLines, let measured = displayRow(line: row), wrappedLines[wrapOwner(row)] != nil {
                let y = EditorPresentation.points(measured.top) + caretRowOffset(line: row)
                scrollToVisible(NSRect(x: 0, y: y, width: 1, height: rowHeight))
            }
            if !wrapsSourceLines { revealHorizontalCaret(in: source) }
        }
        needsDisplay = true
        scheduleInsertionIndicator()
    }

    private func reserveHorizontalCaret(_ rect: NSRect) {
        let width = rect.maxX + lineInset
        if width > max(viewportWidth, horizontalExtent) {
            horizontalExtent = width
            resizeDocument()
        }
    }

    private func revealHorizontalCaret(in source: RustEditorSnapshot) {
        guard let scroll = enclosingScrollView,
              let rect = inputGeometry(NSRange(location: caret, length: 0), source: source)?.rect else { return }
        reserveHorizontalCaret(rect)
        let clip = scroll.contentView
        let bounds = clip.bounds
        let left = rect.minX - lineInset
        let right = rect.maxX + lineInset
        let x = max(0, left < bounds.minX ? left : max(bounds.minX, right - bounds.width))
        if x != bounds.minX {
            clip.scroll(to: NSPoint(x: x, y: bounds.minY))
            scroll.reflectScrolledClipView(clip)
            // Moving the estimated slice can change its position within the clip.
            // If that puts the caret outside the clip, center the new position.
            if let updated = inputGeometry(NSRange(location: caret, length: 0), source: source)?.rect,
               !updated.intersects(visibleRect) {
                reserveHorizontalCaret(updated)
                let maximum = max(0, frame.width - bounds.width)
                let centered = min(maximum, max(0, updated.midX - bounds.width / 2))
                clip.scroll(to: NSPoint(x: centered, y: clip.bounds.minY))
                scroll.reflectScrolledClipView(clip)
            }
        }
    }

    /// Resolve a previously measured offscreen row for explicit geometry
    /// queries without moving the viewport or growing the visible cache.
    private func wrapFragments(at line: Int) -> [WrappedFragment]? {
        guard let row = wrapLayout?.row(line: line), row.is_block == 1 else { return nil }
        if let cached = wrappedLines[row.first_line] { return cached }
        guard presentation?.row(forLine: row.first_line)?.is_block != 1,
              let units = EditorPresentation.units(rowHeight) else { return nil }
        let source = document.snapshot()
        guard wrapLayout?.matches(source) == true else { return nil }
        let rows: [WrappedFragment]
        if let lines = wrapParagraph(at: row.first_line) {
            let views = lines.flatMap { presentation?.inlineViews[$0] ?? [] }
            rows = measureParagraph(lines, source: source, width: wrapWidth, views: views) ?? []
        } else {
            rows = measureWrap(line: row.first_line, source: source, width: wrapWidth)
        }
        return units * UInt64(rows.count) == row.height ? rows : nil
    }

    private func wrapParagraph(at line: Int) -> Range<Int>? {
        presentation?.paragraph(at: line) ?? provisionalProse?.group(at: line, excluding: [])
    }

    private func continuationOffset(line: Int, caret: Int) -> CGFloat {
        let index = wrapFragments(at: line).flatMap { WrappedFragment.index(at: caret, in: $0) } ?? 0
        return CGFloat(index) * rowHeight
    }

    private func caretRowOffset(line: Int) -> CGFloat {
        if let preferred = verticalPosition?.fragment, let rows = wrappedLines[wrapOwner(line)],
           let index = WrappedFragment.index(at: caret, in: rows, preferred: preferred) {
            return CGFloat(index) * rowHeight
        }
        return continuationOffset(line: line, caret: caret)
    }

    private func replaceSelection(with text: String) {
        let selection = sourceSelection
        applySourceInput(selection.location..<NSMaxRange(selection), in: document.snapshot(), text: text)
    }

    @discardableResult
    private func applySourceInput(_ range: Range<Int>, in base: RustEditorSnapshot, text: String,
                                  selection: NSRange? = nil, undoSelection: NSRange? = nil) -> Bool {
        guard editingAllowed, !range.isEmpty || !text.isEmpty else { return false }
        if let handleSourceInput {
            guard base.matches(document.snapshot()) else { return false }
            let caret = selection.flatMap { $0.length == 0 ? $0.location : nil }
            if handleSourceInput(range, text, caret) { return true }
        }
        return applyEdit(range, in: base, text: text, restoring: selection, preserveViewport: false,
                         undoSelection: undoSelection)
    }

    @discardableResult
    public func replace(_ range: Range<Int>, in base: RustEditorSnapshot, with text: String,
                        selection: NSRange? = nil, preserveViewport: Bool = false) -> Bool {
        applyEdit(range, in: base, text: text, restoring: selection, preserveViewport: preserveViewport)
    }

    // Preserve the reading projection during the input transaction, not
    // after the asynchronous markup scan. Only the touched paragraph needs
    // local classification; unrelated paragraphs translate by the line delta.
    private func visibleProseAfterEdit(_ range: Range<Int>, in base: RustEditorSnapshot,
                                       removed: String, inserted: String) -> (paragraphs: [Range<Int>], prefixes: [Int: Int]) {
        guard wrapsSourceLines, !wrappedParagraphEnds.isEmpty else { return ([], [:]) }
        let delta = inserted.utf16.filter { $0 == 10 }.count - removed.utf16.filter { $0 == 10 }.count
        let previousPrefixes = (presentation?.proseIndex ?? provisionalProse)?.prefixes ?? [:]
        var retained: [Range<Int>] = []
        var prefixes: [Int: Int] = [:]
        func retain(_ lines: Range<Int>, shifting shift: Int) {
            retained.append((lines.lowerBound + shift)..<(lines.upperBound + shift))
            for line in lines.dropFirst() {
                prefixes[line + shift] = previousPrefixes[line]
            }
        }
        for first in wrappedParagraphEnds.keys.sorted() {
            guard let end = wrappedParagraphEnds[first], end - first > 1,
                  let head = base.line(first), let tail = base.line(end - 1) else { continue }
            let span = head.lowerBound..<tail.upperBound
            if span.upperBound <= range.lowerBound { retain(first..<end, shifting: 0); continue }
            if range.upperBound < span.lowerBound { retain(first..<end, shifting: delta); continue }
            guard span.lowerBound <= range.lowerBound, range.upperBound < span.upperBound,
                  let original = base.string(in: span), original.utf16.count + inserted.utf16.count <= 8192 else { continue }
            let fresh = (original as NSString).replacingCharacters(in: NSRange(location: range.lowerBound - span.lowerBound, length: range.count), with: inserted)
            let prose = EditorMarkdownProse(fresh)
            retained += prose.paragraphs.map { (first + $0.lowerBound)..<(first + $0.upperBound) }
            for (line, length) in prose.prefixes { prefixes[first + line] = length }
        }
        return (retained, prefixes)
    }

    private func applyEdit(_ range: Range<Int>, in base: RustEditorSnapshot,
                           text: String, restoring selection: NSRange?, preserveViewport: Bool,
                           undoSelection: NSRange? = nil) -> Bool {
        guard editingAllowed, !range.isEmpty || !text.isEmpty,
              let before = base.string(in: range) else { return false }
        let retainedProse = visibleProseAfterEdit(range, in: base, removed: before, inserted: text)
        let clip = preserveViewport ? enclosingScrollView?.contentView : nil
        let origin = clip?.bounds.origin ?? .zero
        let projected = clip.flatMap { _ in displayRow(y: origin.y) }
        let firstLine = projected?.first_line ?? Int(floor(origin.y / rowHeight))
        let firstTop = projected.map { EditorPresentation.points($0.top) } ?? CGFloat(firstLine) * rowHeight
        let firstOffset = clip == nil ? nil : base.line(firstLine)?.lowerBound
        guard let update = document.replace(range, in: base, with: text) else { return false }
        discardComposition()
        let previousSelection = undoSelection ?? sourceSelection
        let current = document.snapshot()
        provisionalProse = retainedProse.paragraphs.isEmpty ? nil : EditorProseIndex(
            source: current, paragraphs: retainedProse.paragraphs, prefixes: retainedProse.prefixes)
        let inserted = range.lowerBound..<(range.lowerBound + text.utf16.count)
        if !usesReplicaUndo {
            undoManager?.registerUndo(withTarget: self) { view in
                MainActor.assumeIsolated {
                    _ = view.applyEdit(inserted, in: view.document.snapshot(), text: before,
                                       restoring: previousSelection, preserveViewport: preserveViewport)
                }
            }
        }
        let nextSelection = selection ?? NSRange(location: inserted.upperBound, length: 0)
        updateSelection(nextSelection, in: current)
        if let presentation {
            self.presentation = presentation.rebased(after: [EditorReplacement(range: range, text: text)],
                                                      onto: current, rowHeight: rowHeight, selection: nextSelection,
                                                      visibleProse: retainedProse.paragraphs,
                                                      visiblePrefixes: retainedProse.prefixes)
        }
        foreground = nil
        resizeDocument()
        if let clip, let firstOffset {
            let moved = firstOffset < range.lowerBound ? firstOffset
                : firstOffset < range.upperBound ? range.lowerBound : firstOffset + inserted.count - range.count
            if let first = current.line(at: moved) {
                let row = displayRow(line: first)
                let top = row.map { EditorPresentation.points($0.top) } ?? CGFloat(first) * rowHeight
                let height = row.map { EditorPresentation.points($0.height) } ?? rowHeight
                let within = min(height - 1, max(0, origin.y - firstTop))
                clip.scroll(to: NSPoint(x: origin.x, y: min(top + within, max(0, frame.height - clip.bounds.height))))
                enclosingScrollView?.reflectScrolledClipView(clip)
            }
        } else {
            revealCaret()
        }
        scheduleAccessibilityUpdate(textChanged: true)
        didEdit?(current, sourceSelection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty { didProduceUpdate?(update) }
        roomSelectionChanged?()
        #else
        _ = update
        #endif
        return true
    }

    /// Replace sorted source ranges as one edit with native Undo and Redo.
    @discardableResult
    public func replaceBatch(_ edits: [EditorReplacement], in base: RustEditorSnapshot,
                             selection: NSRange? = nil, preserveViewport: Bool = false) -> Bool {
        guard editingAllowed, !isComposingText, !edits.isEmpty, base.matches(document.snapshot()) else { return false }
        var forward: [EditorReplacement] = [], inverse: [EditorReplacement] = []
        let length = base.length
        var through = 0, delta = 0
        for edit in edits {
            guard edit.range.lowerBound >= through, edit.range.upperBound <= length,
                  let previous = base.string(in: edit.range) else { return false }
            through = edit.range.upperBound
            if previous.utf8.elementsEqual(edit.text.utf8) { continue }
            let (start, startOverflow) = edit.range.lowerBound.addingReportingOverflow(delta)
            let (end, endOverflow) = start.addingReportingOverflow(edit.text.utf16.count)
            guard !startOverflow, !endOverflow, start >= 0 else { return false }
            forward.append(edit)
            inverse.append(EditorReplacement(range: start..<end, text: previous))
            delta = end - edit.range.upperBound
        }
        guard let first = inverse.first else {
            return selection.map { setSelection($0) } ?? true
        }
        let previousSelection = sourceSelection
        let nextSelection = selection ?? NSRange(location: first.range.upperBound, length: 0)
        guard applyReviewedReplacements(forward, in: base, selection: nextSelection, preserveViewport: preserveViewport) else { return false }
        if !usesReplicaUndo, let manager = undoManager {
            let undoEdits = inverse
            let beginGroup = !manager.isUndoing && !manager.isRedoing
            if beginGroup { manager.beginUndoGrouping() }
            manager.registerUndo(withTarget: self) { view in
                MainActor.assumeIsolated {
                    _ = view.replaceBatch(undoEdits, in: view.document.snapshot(), selection: previousSelection,
                                          preserveViewport: preserveViewport)
                }
            }
            if beginGroup { manager.endUndoGrouping() }
        }
        return true
    }

    /// The host owns undo for this reviewed batch.
    public func applyReviewedReplacements(_ edits: [EditorReplacement], in base: RustEditorSnapshot,
                                          selection: NSRange, preserveViewport: Bool = false) -> Bool {
        guard editingAllowed, !isComposingText, !edits.isEmpty else { return false }
        var length = base.length
        for edit in edits {
            guard edit.range.lowerBound >= 0, edit.range.upperBound <= base.length else { return false }
            let (next, overflow) = length.addingReportingOverflow(edit.text.utf16.count - edit.range.count)
            guard !overflow else { return false }
            length = next
        }
        guard selection.location >= 0, selection.location <= length,
              selection.length >= 0, selection.length <= length - selection.location else { return false }
        let clip = preserveViewport ? enclosingScrollView?.contentView : nil
        let origin = clip?.bounds.origin ?? .zero
        let row = clip.flatMap { _ in displayRow(y: origin.y) }
        let line = row?.first_line ?? Int(floor(origin.y / rowHeight))
        let top = row.map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
        let anchorOffset = clip == nil ? nil : base.line(line)?.lowerBound

        guard let update = document.replace(edits, in: base) else { return false }
        let current = document.snapshot()
        updateSelection(selection, in: current)
        presentation = presentation?.rebased(after: edits, onto: current, rowHeight: rowHeight, selection: selection)
        foreground = nil
        resizeDocument()
        if let clip, let anchorOffset {
            var delta = 0
            for edit in edits {
                if anchorOffset < edit.range.lowerBound { break }
                if anchorOffset < edit.range.upperBound {
                    delta += edit.range.lowerBound - anchorOffset
                    break
                }
                delta += edit.text.utf16.count - edit.range.count
            }
            if let line = current.line(at: anchorOffset + delta) {
                let row = displayRow(line: line)
                let destination = row.map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
                let height = row.map { EditorPresentation.points($0.height) } ?? rowHeight
                let offset = min(max(0, origin.y - top), max(0, height - 1))
                let y = min(destination + offset, max(0, frame.height - clip.bounds.height))
                clip.scroll(to: NSPoint(x: origin.x, y: y))
                enclosingScrollView?.reflectScrolledClipView(clip)
            }
        } else {
            revealCaret()
        }
        scheduleAccessibilityUpdate(textChanged: true)
        didEdit?(current, sourceSelection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty { didProduceUpdate?(update) }
        roomSelectionChanged?()
        #else
        _ = update
        #endif
        return true
    }

    private func adjacent(before: Bool) -> Int {
        let snapshot = document.snapshot()
        let begin = boundary(snapshot, max(0, caret - 128), movingBack: true)
        let end = boundary(snapshot, min(snapshot.length, caret + 128), movingBack: false)
        let unit = before ? caret - 1 : caret
        guard unit >= begin, unit < end, let text = snapshot.string(in: begin..<end) else { return caret }
        let characters = text as NSString
        let index = unit - begin
        let sequence: NSRange
        // Foundation reports CR and LF separately here. AppKit treats the pair as one step.
        if characters.character(at: index) == 13, index + 1 < characters.length, characters.character(at: index + 1) == 10 {
            sequence = NSRange(location: index, length: 2)
        } else if characters.character(at: index) == 10, index > 0, characters.character(at: index - 1) == 13 {
            sequence = NSRange(location: index - 1, length: 2)
        } else {
            sequence = characters.rangeOfComposedCharacterSequence(at: index)
        }
        if before, sequence.location == 0, begin != 0 { return caret }
        if !before, NSMaxRange(sequence) == end - begin, end != snapshot.length { return caret }
        return begin + (before ? sequence.location : NSMaxRange(sequence))
    }

    private func boundary(_ snapshot: RustEditorSnapshot, _ offset: Int, movingBack: Bool) -> Int {
        snapshot.line(at: offset) == nil ? offset + (movingBack ? -1 : 1) : offset
    }

    private static func revealsInline(_ view: EditorInlineView, selection: NSRange) -> Bool {
        selection.location < view.range.upperBound && NSMaxRange(selection) > view.range.lowerBound
    }

    private func measuredInlineWidth(_ view: EditorInlineView, revealed: Bool) -> CGFloat? {
        revealed ? nil : inlineSizes[view.id]?.width
    }

    private func projectText(_ styled: NSMutableAttributedString, sourceText: String, sourceStart: Int,
                             foldEndings: Bool, source: RustEditorSnapshot, draft: MarkedComposition?,
                             views: [EditorInlineView], selection: NSRange?, measuring: Bool)
        -> ([(source: Range<Int>, display: Int)], [(EditorInlineView, Int, Int)]) {
        var endings: [Range<Int>] = []
        if foldEndings {
            let prefixes = (presentation?.proseIndex ?? provisionalProse)?.prefixes ?? [:]
            var offset = 0
            for character in sourceText {
                let end = offset + character.utf16.count
                if character == "\r\n" || character == "\n" || character == "\r" {
                    let line = source.line(at: sourceStart + end)
                    let prefix = line.flatMap { line -> Int? in
                        if let draft {
                            guard let original = draft.sourceLines(forPreviewLine: line).first,
                                  let range = draft.base.line(original),
                                  let length = prefixes[original], length > 0,
                                  draft.previewRange(forUnedited: range.lowerBound..<(range.lowerBound + length))?.lowerBound
                                    == sourceStart + end else { return nil }
                            return length
                        }
                        return prefixes[line]
                    } ?? 0
                    endings.append(offset..<min(styled.length, end + prefix))
                }
                offset = end
            }
        }
        var replacements: [(source: Range<Int>, display: Int)] = []
        var positions: [(EditorInlineView, Int, Int)] = []
        var removed = 0, nextEnding = 0
        func replace(_ range: Range<Int>, with text: NSAttributedString) {
            let display = range.lowerBound - removed
            styled.replaceCharacters(in: NSRange(location: display, length: range.count), with: text)
            replacements.append((range, display))
            removed += range.count - 1
        }
        // Interleave the two replacements in source order. Both shaping and
        // hit testing then use the same index after a folded CRLF and a widget.
        func fold(before end: Int) {
            while nextEnding < endings.count, endings[nextEnding].lowerBound < end {
                let ending = endings[nextEnding]
                let attributes = styled.attributes(at: ending.lowerBound - removed, effectiveRange: nil)
                replace(ending, with: NSAttributedString(string: " ", attributes: attributes))
                nextEnding += 1
            }
        }
        for view in views {
            let local = (view.range.lowerBound - sourceStart)..<(view.range.upperBound - sourceStart)
            fold(before: local.lowerBound)
            // A malformed view cannot consume a paragraph's line ending.
            guard nextEnding == endings.count || endings[nextEnding].lowerBound >= local.upperBound else { continue }
            let start = local.lowerBound - removed
            let revealed = selection.map { Self.revealsInline(view, selection: $0) } ?? false
            if revealed && !measuring { continue }
            // Keep an equation atomic before its native measurement arrives
            // and while the user reads its literal source.
            let fallback = { () -> CGFloat in
                literalInlineWidth(styled, range: NSRange(location: start, length: local.count))
            }
            let width = measuredInlineWidth(view, revealed: revealed) ?? (measuring ? fallback() : nil)
            if let width, let run = inlineRun(width: width) {
                let placeholder = NSAttributedString(string: "\u{FFFC}", attributes: [
                    NSAttributedString.Key(kCTRunDelegateAttributeName as String): run,
                    .foregroundColor: NSColor.clear,
                ])
                replace(local, with: placeholder)
                positions.append((view, start, start + 1))
            } else {
                positions.append((view, start, start + local.count))
            }
        }
        fold(before: Int.max)
        return (replacements, positions)
    }

    // A revision fixes each paragraph's inline view order. Compare the widths
    // in that order. A revealed or still-unmeasured attachment falls back to
    // its literal source width. Marked text stays outside the source cache.
    private func wrapMeasurement(for key: WrapMeasurementKey?, inlineWidths: [CGFloat?] = [],
                                 shape: () -> WrapMeasurements?) -> WrapMeasurements? {
        if let key, let cached = wrapMeasurements[key] {
            if cached.inlineWidths == inlineWidths { return cached }
            wrapMeasurements.removeValue(forKey: key)
            wrapMeasurementUnits -= cached.sourceUnits
        }
        guard let measured = shape() else { return nil }
        if let key, measured.sourceUnits <= Self.wrapMeasurementUnitLimit - wrapMeasurementUnits {
            wrapMeasurements[key] = measured
            wrapMeasurementUnits += measured.sourceUnits
        }
        return measured
    }

    private func measureParagraph(_ lines: Range<Int>, source: RustEditorSnapshot, width: CGFloat,
                                  views: [EditorInlineView], draft: MarkedComposition? = nil,
                                  reuse: Bool = false) -> [WrappedFragment]? {
        guard let limit = EditorPresentation.units(width).flatMap(UInt32.init(exactly:)), limit > 0 else { return nil }
        let key: WrapMeasurementKey? = reuse && draft == nil ? .paragraph(lines.lowerBound) : nil
        let selection = draft == nil ? sourceSelection : nil
        let inlineWidths = views.map { view in
            measuredInlineWidth(view, revealed: selection.map { Self.revealsInline(view, selection: $0) } ?? false)
        }
        let measurement = wrapMeasurement(for: key, inlineWidths: inlineWidths) {
            guard let first = source.line(lines.lowerBound), let last = source.line(lines.upperBound - 1),
                  last.upperBound - first.lowerBound <= EditorProseIndex.wrapUnitLimit,
                  var authored = source.string(in: first.lowerBound..<last.upperBound) else { return nil }
            if authored.last?.isNewline == true { authored.removeLast() }
            let styled = NSMutableAttributedString(string: authored, attributes: [.font: font])
            if let draft, let presentation {
                draft.style(styled, start: first.lowerBound, presentation: presentation)
            } else {
                presentation?.style(styled, sourceStart: first.lowerBound)
            }
            let end = first.lowerBound + styled.length
            let nearby = views.filter { $0.range.upperBound <= end }
            let (replacements, _) = projectText(styled, sourceText: authored, sourceStart: first.lowerBound,
                                                foldEndings: true, source: source, draft: draft,
                                                views: nearby, selection: selection, measuring: true)
            let projection = ShapedEditorLine(line: CTLineCreateWithAttributedString(styled), xOrigin: 0,
                                              sourceStart: first.lowerBound, sourceLength: authored.utf16.count,
                                              replacements: replacements, inlineFrames: [])
            return WrapMeasurements(text: styled.string, projection: projection, inlineWidths: inlineWidths)
        }
        guard let measurement else { return nil }
        if measurement.width <= width {
            let source = measurement.projection.sourceStart
            return [WrappedFragment(source: source..<(source + measurement.projection.sourceLength), indent: 0)]
        }
        return measureRows(measurement, limit: limit, code: false)
    }

    private func measureWrap(line: Int, source: RustEditorSnapshot, width: CGFloat, draft: MarkedComposition? = nil,
                             reuse: Bool = false) -> [WrappedFragment] {
        guard let limit = EditorPresentation.units(width).flatMap(UInt32.init(exactly:)), limit > 0 else { return [] }
        let key: WrapMeasurementKey? = reuse && draft == nil ? .line(line) : nil
        guard let range = source.line(line), !range.isEmpty, range.count <= EditorProseIndex.wrapUnitLimit else { return [] }
        let measurement = wrapMeasurement(for: key) {
            guard var text = source.string(in: range) else { return nil }
            if text.last?.isNewline == true { text.removeLast() }
            let styled = NSMutableAttributedString(string: text, attributes: [.font: font])
            if let presentation {
                if let draft { draft.style(styled, start: range.lowerBound, presentation: presentation) }
                else { presentation.style(styled, sourceStart: range.lowerBound) }
            }
            let projection = ShapedEditorLine(line: CTLineCreateWithAttributedString(styled), xOrigin: 0,
                                              sourceStart: range.lowerBound, sourceLength: styled.length,
                                              replacements: [], inlineFrames: [])
            return WrapMeasurements(text: text, projection: projection)
        }
        guard let measurement, measurement.width > width else { return [] }
        let code = presentation?.codeLines.contains(draft.flatMap {
            $0.sourceLines(forPreviewLine: line).first ?? $0.base.line(at: $0.sourceRange.lowerBound)
        } ?? line) == true
        let ending = (range.lowerBound + measurement.projection.sourceLength)..<range.upperBound
        let window = draft == nil ? codeWrapScope(at: line, source: source).map { scope in
            scope.window(range, endingBytes: source.string(in: ending)?.utf8.count ?? 0)
        } : nil
        return measureRows(measurement, limit: limit, code: code, codeWindow: window)
    }

    private func codeWrapScope(at line: Int, source: RustEditorSnapshot) -> CodeWrapScope? {
        guard let presentation, let region = presentation.codeWrapRegion(at: line, source: source),
              region.lines.count > 1 else { return nil }
        if region.source.count <= CodeWrapRegion.immediateUnitLimit {
            return presentation.immediateCodeScope(region, source: source)
        }
        return largeCodeScope?.region == region && !codeScopeNeedsLayout ? largeCodeScope?.scope : nil
    }

    private func resetLargeCodeScope() {
        largeCodeScopeRequest?.task.cancel()
        largeCodeScopeRequest = nil
        largeCodeScope = nil
        codeScopeNeedsLayout = false
    }

    private func prepareLargeCodeScope(_ region: CodeWrapRegion?, source: RustEditorSnapshot) {
        if let region, largeCodeScopeRequest?.region == region { return }
        largeCodeScopeRequest?.task.cancel()
        largeCodeScopeRequest = nil
        guard let region, largeCodeScope?.region != region, window != nil else { return }
        let id = UUID(), generation = presentationGeneration, worker = largeCodeScopeWorker
        let task = Task.detached(priority: .utility) { [weak self] in
            try? await Task.sleep(for: .milliseconds(50))
            guard !Task.isCancelled else { return }
            let scope = await worker.index(region, source: source)
            guard !Task.isCancelled else { return }
            await self?.installLargeCodeScope(scope, region: region, request: id, generation: generation, source: source)
        }
        largeCodeScopeRequest = (id, region, task)
    }

    private func installLargeCodeScope(_ scope: CodeWrapScope?, region: CodeWrapRegion, request: UUID,
                                       generation: UInt64, source: RustEditorSnapshot) {
        guard largeCodeScopeRequest?.id == request, presentationGeneration == generation,
              source.matches(document.snapshot()) else { return }
        largeCodeScopeRequest = nil
        largeCodeScope = (region, scope)
        codeScopeNeedsLayout = scope != nil
        if codeScopeNeedsLayout && composition == nil { updateBlockViews() }
    }

    private func longWrapInput(line: Int, range: Range<Int>, selection: NSRange) -> LongWrapInput? {
        let views = presentation?.inlineViews[line] ?? []
        let code = presentation?.codeLines.contains(line) == true
        let maximum = code && !views.isEmpty ? Self.wholeLineWrapLimit : Self.largeLineWrapLimit
        guard range.count <= maximum, views.count <= Self.longWrapAttachmentLimit else { return nil }
        let attachments = views.map { view in
            LongWrapInput.Attachment(source: view.range,
                width: measuredInlineWidth(view, revealed: Self.revealsInline(view, selection: selection)))
        }
        return LongWrapInput(line: line, range: range, code: code, attachments: attachments)
    }

    // Keep a viewport-sized set of measurements across width changes and one
    // recent whole line across source revisions. Retain its exact text,
    // relative font runs and attachment geometry, with no old source snapshot.
    // Larger lines still shape in windows whose starts depend on the row breaks.
    // Their immutable lexical index survives a width change, and the existing
    // source and presentation invalidation retires it even for same-size edits.
    // Publish the leading result before measuring the rest. Its new height
    // can fill the viewport and remove the following lines from the request.
    private func prepareLongWrap(_ candidates: [LongWrapInput],
                                 source: RustEditorSnapshot, width: CGFloat) {
        if longWrapRequest?.inputs == candidates { return }
        longWrapRequest?.task.cancel()
        longWrapRequest = nil
        guard !candidates.isEmpty, let limit = EditorPresentation.units(width).flatMap(UInt32.init(exactly:)), limit > 0 else { return }
        let id = UUID(), font = horizontalFont, styles = presentation?.wrapStyles
        let cached = longWrapGeometry
        let recent = recentLongWrapMeasurement
        let recentLarge = recentLargeWraps.last
        let codeScopes = Dictionary(uniqueKeysWithValues: candidates.compactMap { input in
            input.code && input.attachments.isEmpty
                ? codeWrapScope(at: input.line, source: source).map { (input.line, $0) }
                : nil
        })
        let task = Task.detached(priority: .utility) { [weak self] in
            var results: [MeasuredLongWrap] = []
            for (index, input) in candidates.enumerated() {
                guard !Task.isCancelled else { return }
                let live = cached[input.line]
                let scope = codeScopes[input.line]
                let fragments: [WrappedFragment]
                let measurement: LongWrapMeasurement?
                let codeIndex: LongCodeWrapIndex?
                if let live, live.input == input {
                    fragments = Self.wrapMeasuredLongLine(live, limit: limit, pointSize: CTFontGetSize(font.core), scope: scope)
                    measurement = live
                    codeIndex = nil
                } else {
                    let indexed = recentLarge?.result.input == input ? recentLarge?.codeIndex : nil
                    (fragments, measurement, codeIndex) = Self.measureLongWrap(input, source: source, font: font,
                        styles: styles, limit: limit, cached: live ?? recent, codeIndex: indexed, scope: scope)
                }
                let result: MeasuredLongWrap = (LongWrapResult(request: id, input: input, fragments: fragments), measurement, codeIndex)
                if index == 0, candidates.count > 1 {
                    let remaining = Array(candidates.dropFirst())
                    guard await self?.installLongWrap([result], remaining: remaining, request: id,
                                                      source: source, width: width) == true else { return }
                } else {
                    results.append(result)
                }
            }
            _ = await self?.installLongWrap(results, remaining: [], request: id, source: source, width: width)
        }
        longWrapRequest = (id, candidates, task)
    }

    private func installLongWrap(_ results: [MeasuredLongWrap], remaining: [LongWrapInput],
                                 request: UUID, source: RustEditorSnapshot, width: CGFloat) -> Bool {
        guard !Task.isCancelled, longWrapRequest?.id == request,
              wrapWidth == width, source.matches(document.snapshot()) else { return false }
        if remaining.isEmpty { longWrapRequest = nil }
        else { longWrapRequest?.inputs = remaining }
        for (row, _, codeIndex) in results {
            longWrapRows[row.input.line] = row
            longWrapGeometry.removeValue(forKey: row.input.line)
            if row.input.range.count > Self.wholeLineWrapLimit, row.fragments.count > 1 {
                if recentLargeWraps.first?.result.input != row.input { recentLargeWraps.removeAll() }
                recentLargeWraps.removeAll { $0.width == width }
                recentLargeWraps.append((width, row, codeIndex))
                if recentLargeWraps.count > 2 { recentLargeWraps.removeFirst() }
            }
        }
        var available = Self.longWrapViewportBudget - longWrapGeometry.values.reduce(0) { $0 + $1.input.range.count }
        for (row, measurement, _) in results {
            if let measurement, row.input.range.count <= available {
                longWrapGeometry[row.input.line] = measurement
                recentLongWrapMeasurement = measurement
                available -= row.input.range.count
            }
        }
        updateBlockViews()
        return longWrapRequest?.id == request
    }

    private nonisolated static func measureLongWrap(_ input: LongWrapInput, source: RustEditorSnapshot,
                                                    font: HorizontalFont, styles: EditorWrapStyles?,
                                                    limit: UInt32, cached: LongWrapMeasurement?, codeIndex: LongCodeWrapIndex?,
                                                    scope: CodeWrapScope?)
        -> ([WrappedFragment], LongWrapMeasurement?, LongCodeWrapIndex?) {
        let pointSize = CTFontGetSize(font.core)
        let range = input.range
        guard var text = source.string(in: range) else { return ([], nil, nil) }
        let endingBytes = text.last.flatMap { $0.isNewline ? String($0).utf8.count : nil } ?? 0
        if endingBytes > 0 { text.removeLast() }
        if range.count <= wholeLineWrapLimit {
            let fonts: [EditorWrapStyles.FontRun]
            do { fonts = try styles?.fontRuns(start: range.lowerBound, length: text.utf16.count) ?? [] }
            catch { return ([], nil, nil) }
            let geometry: WrapGeometry
            if let cached, cached.matches(input, text: text, fonts: fonts) {
                geometry = cached.geometry
            } else if let measured = measureLongWrapChunk(text, start: range.lowerBound,
                       attachments: input.attachments[...], font: font, style: { styled in
                for run in fonts { styled.addAttribute(.font, value: run.font, range: run.range) }
            }) {
                geometry = measured
            } else { return ([], nil, nil) }
            let measurement = LongWrapMeasurement(input: input, text: text, fonts: fonts, geometry: geometry,
                                                  endingBytes: endingBytes)
            return (wrapMeasuredLongLine(measurement, limit: limit, pointSize: pointSize, scope: scope), measurement, nil)
        }
        let indexed = input.code && scope == nil ? (codeIndex ?? LongCodeWrapIndex(text)) : nil
        let window = scope?.window(range, endingBytes: endingBytes)
            ?? indexed.map { CodeWrapWindow(index: $0, range: 0..<text.utf16.count, indent: nil) }
        guard !input.code || window != nil else { return ([], nil, nil) }
        let rows = measureLargeLine(text as NSString, start: range.lowerBound, attachments: input.attachments,
                                    font: font, styles: styles, limit: limit, codeWindow: window)
        return (rows, nil, indexed)
    }

    private nonisolated static func wrapMeasuredLongLine(_ measurement: LongWrapMeasurement,
                                                         limit: UInt32, pointSize: CGFloat,
                                                         scope: CodeWrapScope?) -> [WrappedFragment] {
        let geometry = measurement.geometry
        let window = scope?.window(measurement.input.range, endingBytes: measurement.endingBytes)
        let rows = wrapLongGeometry(geometry, limit: limit, code: measurement.input.code, pointSize: pointSize,
                                    codeWindow: window)
        let shift = measurement.input.range.lowerBound - geometry.sourceStart
        guard shift != 0 else { return rows }
        return rows.map {
            WrappedFragment(source: ($0.source.lowerBound + shift)..<($0.source.upperBound + shift), indent: $0.indent)
        }
    }

    private nonisolated static func measureLargeLine(_ text: NSString, start: Int,
                                                     attachments: [LongWrapInput.Attachment],
                                                     font: HorizontalFont, styles: EditorWrapStyles?,
                                                     limit: UInt32, codeWindow: CodeWrapWindow?) -> [WrappedFragment] {
        let length = text.length
        var offset = 0
        var codeIndent: UInt32?
        var result: [WrappedFragment] = []
        while offset < length {
            guard !Task.isCancelled else { return [] }
            let remaining = attachments.drop { $0.source.upperBound <= start + offset }
            var end = min(length, offset + largeLineShapeWindow)
            if let codeWindow, end < length {
                let origin = codeWindow.range.lowerBound
                end = hick_editor_code_wrap_window_end(codeWindow.index.handle, origin + end) - origin
            } else if codeWindow == nil, end < length {
                end = text.rangeOfComposedCharacterSequence(at: end).location
                if let crossing = remaining.first(where: { $0.source.upperBound > start + end }),
                   crossing.source.lowerBound < start + end {
                    end = crossing.source.lowerBound - start
                }
            }
            guard end > offset else { return [] }
            let chunk = text.substring(with: NSRange(location: offset, length: end - offset))
            let views = remaining.prefix { $0.source.upperBound <= start + end }
            let window = codeWindow.map { window in
                let origin = window.range.lowerBound
                let final = end == length
                let upper = final ? window.range.upperBound : origin + end
                return CodeWrapWindow(index: window.index, range: (origin + offset)..<upper,
                                      indent: codeIndent, endingBytes: final ? window.endingBytes : 0)
            }
            guard let geometry = measureLongWrapChunk(chunk, start: start + offset, attachments: views, font: font,
                style: { try styles?.apply(to: $0, start: start + offset) }) else { return [] }
            let rows = wrapLongGeometry(geometry, limit: limit, code: window != nil,
                                        pointSize: CTFontGetSize(font.core), codeWindow: window)
            guard !rows.isEmpty else { return [] }
            let final = end == length
            let commit = final ? rows.count : max(1, rows.count - 8)
            guard result.count + commit <= largeLineRowLimit else { return [] }
            result.append(contentsOf: rows.prefix(commit))
            if final { return result }
            // Re-shape the uncommitted rows with the next window. A long
            // cluster, an unusual viewport, or missing metrics can leave no
            // complete row to commit. In that case keep the readable fallback.
            guard rows.indices.contains(commit), rows[commit].source.lowerBound > start + offset else { return [] }
            if window != nil, codeIndent == nil {
                codeIndent = EditorPresentation.units(rows[1].indent).flatMap(UInt32.init(exactly:))
            }
            offset = rows[commit].source.lowerBound - start
        }
        return result
    }

    private nonisolated static func measureLongWrapChunk(_ text: String, start: Int,
                                                         attachments: ArraySlice<LongWrapInput.Attachment>,
                                                         font: HorizontalFont, style: (NSMutableAttributedString) throws -> Void) -> WrapGeometry? {
        let styled = NSMutableAttributedString(string: text, attributes: [.font: font.core])
        do { try style(styled) } catch { return nil }
        let sourceLength = styled.length
        var replacements: [(source: Range<Int>, display: Int)] = []
        var removed = 0
        for attachment in attachments {
            guard !Task.isCancelled else { return nil }
            let local = (attachment.source.lowerBound - start)..<(attachment.source.upperBound - start)
            guard local.upperBound <= sourceLength else { continue }
            let display = local.lowerBound - removed
            let runRange = NSRange(location: display, length: local.count)
            let width = attachment.width ?? literalInlineWidth(styled, range: runRange)
            guard let run = inlineRun(width: width) else { return nil }
            let placeholder = NSAttributedString(string: "\u{FFFC}", attributes: [
                NSAttributedString.Key(kCTRunDelegateAttributeName as String): run,
            ])
            styled.replaceCharacters(in: runRange, with: placeholder)
            replacements.append((local, display))
            removed += local.count - 1
        }
        let projection = ShapedEditorLine(line: CTLineCreateWithAttributedString(styled), xOrigin: 0,
                                          sourceStart: start, sourceLength: sourceLength,
                                          replacements: replacements, inlineFrames: [])
        return wrapGeometry(styled.string, projection: projection)
    }

    private nonisolated static func wrapLongGeometry(_ geometry: WrapGeometry, limit: UInt32, code: Bool,
                                                      pointSize: CGFloat, codeWindow: CodeWrapWindow? = nil) -> [WrappedFragment] {
        let rows = measureRows(geometry, limit: limit, code: code, pointSize: pointSize, codeWindow: codeWindow)
        // The normal draw path shapes a full fragment. A single overwide token
        // must not turn that into a large synchronous text read and glyph pass.
        return rows.allSatisfy { $0.source.count <= EditorProseIndex.wrapUnitLimit } ? rows : []
    }

    private nonisolated static func wrapGeometry(_ text: String, projection: ShapedEditorLine) -> WrapGeometry? {
        let shaped = projection.line
        let units = text.utf16.count
        guard units <= Int(Int32.max) else { return nil }
        var advances = [CGFloat](repeating: 0, count: units + 1)
        var copiedIndices: [CFIndex] = []
        var copiedSizes: [CGSize] = []
        let entireRun = CFRange(location: 0, length: 0)
        for run in CTLineGetGlyphRuns(shaped) as! [CTRun] {
            let count = CTRunGetGlyphCount(run)
            guard count > 0 else { continue }
            let indices = CTRunGetStringIndicesPtr(run)
            let sizes = CTRunGetAdvancesPtr(run)
            if indices == nil {
                if copiedIndices.count < count { copiedIndices = [CFIndex](repeating: 0, count: count) }
                CTRunGetStringIndices(run, entireRun, &copiedIndices)
            }
            if sizes == nil {
                if copiedSizes.count < count { copiedSizes = [CGSize](repeating: .zero, count: count) }
                CTRunGetAdvances(run, entireRun, &copiedSizes)
            }
            withExtendedLifetime(run) {
                for glyph in 0..<count {
                    let index = indices?[glyph] ?? copiedIndices[glyph]
                    guard index >= 0, index < units else { continue }
                    let size = sizes?[glyph] ?? copiedSizes[glyph]
                    advances[index + 1] += max(0, size.width)
                }
            }
        }
        // Shape windows have bounded UTF-16 length. Index their compact
        // measurements by byte and leave non-boundary bytes invalid.
        let bytes = Array(text.utf8)
        var prefix = [WrapGeometry.Point](repeating: .init(offset: -1, width: 0), count: bytes.count + 1)
        prefix[0] = .init(offset: 0, width: 0)
        var byte = 0, offset = 0
        var advance: CGFloat = 0
        for scalar in text.unicodeScalars {
            byte += scalar.utf8.count
            let end = offset + scalar.utf16.count
            for index in (offset + 1)...end { advance += advances[index] }
            guard let measured = EditorPresentation.units(advance).flatMap(UInt32.init(exactly:)) else { return nil }
            offset = end
            prefix[byte] = .init(offset: Int32(offset), width: measured)
        }
        return WrapGeometry(bytes: bytes, prefix: prefix, projection: projection)
    }

    private func measureRows(_ measurements: WrapMeasurements, limit: UInt32, code: Bool,
                             codeWindow: CodeWrapWindow? = nil) -> [WrappedFragment] {
        if measurements.geometry == nil {
            measurements.geometry = Self.wrapGeometry(measurements.text, projection: measurements.projection)
        }
        guard let geometry = measurements.geometry else { return [] }
        return Self.measureRows(geometry, limit: limit, code: code, pointSize: font.pointSize, codeWindow: codeWindow)
    }

    private nonisolated static func measureRows(_ geometry: WrapGeometry, limit: UInt32, code: Bool,
                                                pointSize: CGFloat, codeWindow: CodeWrapWindow? = nil) -> [WrappedFragment] {
        let bytes = geometry.bytes
        guard !bytes.isEmpty else { return [] }
        let indentation = bytes.prefix { $0 == 32 || $0 == 9 }.count
        let fontStep = UInt32(clamping: EditorPresentation.units(pointSize) ?? 0)
        let indent = min(limit / 3, min(limit / 3, geometry.point(at: indentation)?.width ?? 0) + min(limit / 3, fontStep))
        let measureContext = WrapMeasureContext(geometry: geometry, endingBytes: codeWindow?.endingBytes ?? 0)
        let measure: HickEditorMeasurePrefix = { context, byte, out in
            guard let context, let out,
                  let point = context.assumingMemoryBound(to: WrapMeasureContext.self).pointee.point(at: byte)
            else { return false }
            out.pointee = point.width
            return true
        }
        let layout = bytes.withUnsafeBufferPointer { input in
            withUnsafePointer(to: measureContext) { pointer in
                let context = UnsafeMutableRawPointer(mutating: pointer)
                if let codeWindow {
                    return hick_editor_code_wrap_window(codeWindow.index.handle, codeWindow.range.lowerBound,
                        codeWindow.range.upperBound, limit, codeWindow.indent ?? indent, context, measure)
                }
                if code {
                    return hick_editor_wrap_code(input.baseAddress, input.count, limit, indent, context, measure)
                }
                return hick_editor_wrap_prose(input.baseAddress, input.count, limit, true, context, measure)
            }
        }
        guard let layout else { return [] }
        defer { hick_editor_wrap_close(layout) }
        return (0..<hick_editor_wrap_count(layout)).compactMap { index in
            var row = HickEditorWrapRow()
            guard hick_editor_wrap_row(layout, index, &row), let start = measureContext.point(at: row.start),
                  let end = measureContext.point(at: row.end) else { return nil }
            return WrappedFragment(source: geometry.sourceOffset(Int(start.offset))..<geometry.sourceOffset(Int(end.offset)),
                                   indent: EditorPresentation.points(UInt64(row.indent)))
        }
    }
}
</host:copy>

## Connect the SwiftUI replica to a Hickory room

Open one socket for the mounted replica. The room seeds the source and admits
editing after the first response. If the connection drops later, the replica
keeps its draft and reconciles through state vectors on reconnect. Deliver
remote bytes on the UI thread so text, selection and geometry move together.

An open but silent socket needs a deadline as well. Allow eight seconds for
initial sync. After admission, probe with WebSocket pings at intervals of at
least twelve seconds and allow five seconds for the pong. Only a reply from
the active socket can clear its deadline. Retry from half a second up to eight
seconds, resetting the delay after sync so a brief later outage recovers quickly.

The awareness field carries the same relative-position bytes as the browser
host. Refresh the local lease and remove a lost peer's caret after expiry. A
caret whose history has yet to arrive remains invisible until the replica can
resolve it.

The AppKit and UIKit hosts share the adapter below. Each host manages its
own view and source selection. The room client handles WebSocket sync,
admission, reconnect and presence without knowing how either host lays
out text.

<host:copy id="editor-swiftui-room">
#if HICKORY_EDITOR_COLLABORATION
@MainActor
private protocol RustEditorRoomHost: AnyObject {
    var roomReplica: RustEditorReplica? { get }
    var roomCaretPosition: Data? { get }
    var roomAllowsEditing: Bool { get set }
    func stageRoomPreview(_ expected: RustEditorSnapshot) -> Bool
    func admitRoomPreview() -> Bool
    func bindRoom(update: @escaping (Data) -> Void, caretChanged: @escaping () -> Void)
    func applyRemote(_ update: Data) -> Bool
    func setPeerCaret(clientID: UInt32, relativePosition: Data?)
}

#if os(macOS)
extension RustEditorView: RustEditorRoomHost {
    fileprivate var roomReplica: RustEditorReplica? { document.replica }
    fileprivate var roomCaretPosition: Data? {
        roomReplica?.relativePosition(in: document.snapshot(), offset: activeSourceCaret)
    }

    fileprivate func stageRoomPreview(_ expected: RustEditorSnapshot) -> Bool {
        guard !isComposingText, document.stageSavedPreview(matching: expected) else { return false }
        documentUndoManager?.removeAllActions()
        return true
    }

    fileprivate func admitRoomPreview() -> Bool { document.admitSavedPreview() }

    fileprivate func bindRoom(update: @escaping (Data) -> Void, caretChanged: @escaping () -> Void) {
        didProduceUpdate = update
        roomSelectionChanged = caretChanged
    }
}
#elseif os(iOS)
extension RustEditorSurface: RustEditorRoomHost {
    fileprivate var roomReplica: RustEditorReplica? { document.replica }
    fileprivate var roomCaretPosition: Data? { localCaretPosition }

    fileprivate func stageRoomPreview(_ expected: RustEditorSnapshot) -> Bool {
        guard !input.hasMarkedInput, document.stageSavedPreview(matching: expected) else { return false }
        undoEdits.removeAll()
        redoEdits.removeAll()
        return true
    }

    fileprivate func admitRoomPreview() -> Bool {
        guard document.admitSavedPreview() else { return false }
        base = snapshot
        container.setNeedsLayout()
        return true
    }

    fileprivate func bindRoom(update: @escaping (Data) -> Void, caretChanged: @escaping () -> Void) {
        roomDidProduceUpdate = update
        roomSelectionChanged = caretChanged
    }
}
#endif

private struct RoomFrame {
    private var bytes: [UInt8]
    private var index = 0

    init(_ bytes: Data = Data()) { self.bytes = Array(bytes) }
    var data: Data { Data(bytes) }
    var more: Bool { index < bytes.count }

    mutating func put(_ value: UInt64) {
        var remaining = value
        while remaining >= 128 {
            bytes.append(UInt8(remaining & 127) | 128)
            remaining >>= 7
        }
        bytes.append(UInt8(remaining))
    }

    mutating func put(_ data: Data) {
        put(UInt64(data.count))
        bytes.append(contentsOf: data)
    }

    mutating func number() throws -> UInt64 {
        var value: UInt64 = 0
        for shift in stride(from: 0, through: 63, by: 7) {
            guard more else { throw RoomProtocolError.invalidFrame }
            let byte = bytes[index]
            index += 1
            let payload = UInt64(byte & 127)
            guard payload <= UInt64.max >> shift else { throw RoomProtocolError.invalidFrame }
            value |= payload << shift
            if byte < 128 { return value }
        }
        throw RoomProtocolError.invalidFrame
    }

    mutating func payload() throws -> Data {
        guard let count = Int(exactly: try number()), count <= bytes.count - index else {
            throw RoomProtocolError.invalidFrame
        }
        let range = index..<(index + count)
        index += count
        return Data(bytes[range])
    }
}

private enum RoomProtocolError: Error { case invalidFrame, rejectedUpdate, previewConflict }

@MainActor
public final class RustEditorRoom {
    public enum State: Equatable { case connecting, synced, offline, failed, closed }
    public private(set) var state: State = .connecting {
        didSet { if state != oldValue { didChangeState?(state) } }
    }
    public var didChangeState: ((State) -> Void)?

    private let replica: RustEditorReplica
    private weak var editor: (any RustEditorRoomHost)?
    private let endpoint: URL
    private let session: URLSession
    private var socket: URLSessionWebSocketTask?
    private var reader: Task<Void, Never>?
    private var writer: Task<Void, Never>?
    private var heartbeat: Task<Void, Never>?
    private var reconnect: Task<Void, Never>?
    private var responseDeadline: Task<Void, Never>?
    private var lastProbe: ContinuousClock.Instant?
    private var retryCount = 0
    private var outgoing: [Data] = []
    private var admitted = false
    private var suspended = false
    private var hasLocalEdits = false
    private var caretPosition: Data?
    private var clock: UInt64 = 0
    private var lastPresence: ContinuousClock.Instant?

    private struct Peer {
        let clock: UInt64
        var lastSeen: ContinuousClock.Instant
        var position: Data?
    }
    private var peers: [UInt32: Peer] = [:]

    public convenience init?(surface: RustEditorSurface, endpoint: URL, session: URLSession = .shared,
                             adoptingSavedSource expected: RustEditorSnapshot? = nil) {
        #if os(macOS)
        self.init(editor: surface.editor, endpoint: endpoint, session: session, adoptingSavedSource: expected)
        #else
        self.init(editor: surface, endpoint: endpoint, session: session, adoptingSavedSource: expected)
        #endif
    }

    private init?(editor: any RustEditorRoomHost, endpoint: URL, session: URLSession,
                  adoptingSavedSource expected: RustEditorSnapshot?) {
        guard ["ws", "wss"].contains(endpoint.scheme?.lowercased() ?? "") else { return nil }
        if let expected, !editor.stageRoomPreview(expected) { return nil }
        guard let replica = editor.roomReplica else { return nil }
        self.replica = replica
        self.editor = editor
        self.endpoint = endpoint
        self.session = session
        editor.roomAllowsEditing = false
        editor.bindRoom(update: { [weak self] update in
            guard let self else { return }
            self.hasLocalEdits = true
            self.sendSync(2, update)
        }, caretChanged: { [weak self] in self?.publishCaret() })
        connect()
        heartbeat = Task { @MainActor [weak self] in
            while !Task.isCancelled {
                do { try await Task.sleep(for: .seconds(3)) } catch { return }
                guard let self else { return }
                self.expireCarets()
                if self.state == .synced {
                    self.probeConnection()
                    if self.lastPresence.map({ $0.duration(to: .now) >= .seconds(15) }) ?? true {
                        self.sendPresence()
                    }
                }
            }
        }
    }

    deinit {
        reader?.cancel()
        writer?.cancel()
        heartbeat?.cancel()
        reconnect?.cancel()
        responseDeadline?.cancel()
        socket?.cancel(with: .goingAway, reason: nil)
    }

    /// Pause the socket for a host lifecycle transition. An admitted editor can still edit locally.
    public func suspend() {
        guard !suspended, state != .closed, state != .failed else { return }
        suspended = true
        reconnect?.cancel(); reconnect = nil
        resetConnection()
        state = .offline
    }

    public func resume() {
        guard suspended, state != .closed, state != .failed else { return }
        suspended = false
        connect()
    }

    /// Bring down presence before closing. The mounted replica remains readable.
    public func close() async {
        guard state != .closed else { return }
        let connection = socket
        let removal = presenceFrame(removing: true)
        let pending = writer
        editor?.roomAllowsEditing = false
        state = .closed
        heartbeat?.cancel()
        reconnect?.cancel(); reconnect = nil
        cancelResponseDeadline()
        reader?.cancel()
        clearCarets()
        await pending?.value
        socket = nil
        outgoing.removeAll()
        if let connection {
            if let removal { try? await connection.send(.data(removal)) }
            connection.cancel(with: .normalClosure, reason: nil)
        }
    }

    private func connect() {
        guard socket == nil, !suspended, state != .closed, state != .failed else { return }
        reconnect?.cancel(); reconnect = nil
        state = .connecting
        guard !suspended, state == .connecting else { return }
        let connection = session.webSocketTask(with: endpoint)
        socket = connection
        connection.resume()
        requireResponse(from: connection, within: .seconds(8))
        if let vector = replica.stateVector() { sendSync(0, vector) }
        reader = Task { @MainActor [weak self, weak connection] in
            guard let connection else { return }
            while !Task.isCancelled {
                do {
                    let message = try await connection.receive()
                    guard let self, self.socket === connection, self.state != .closed else { return }
                    if case .data(let data) = message { try self.receive(data) }
                } catch is RoomProtocolError {
                    self?.fail(connection)
                    return
                } catch {
                    self?.disconnected(connection)
                    return
                }
            }
        }
    }

    private func sendSync(_ kind: UInt64, _ update: Data) {
        var frame = RoomFrame()
        frame.put(0)
        frame.put(0)
        frame.put(kind)
        frame.put(update)
        send(frame.data)
    }

    private func send(_ frame: Data) {
        guard let connection = socket, state != .closed && state != .failed else { return }
        outgoing.append(frame)
        guard writer == nil else { return }
        writer = Task { @MainActor [weak self, weak connection] in
            guard let connection else { return }
            while let self, self.socket === connection, !self.outgoing.isEmpty, !Task.isCancelled {
                let next = self.outgoing.removeFirst()
                do { try await connection.send(.data(next)) }
                catch { self.disconnected(connection); return }
            }
            if let self, self.socket === connection { self.writer = nil }
        }
    }

    private func disconnected(_ connection: URLSessionWebSocketTask) {
        guard socket === connection, state != .closed && state != .failed else { return }
        resetConnection()
        state = .offline
        guard !suspended, state == .offline else { return }
        let delay = Duration.milliseconds(500 << retryCount)
        retryCount = min(retryCount + 1, 4)
        reconnect = Task { @MainActor [weak self] in
            do { try await Task.sleep(for: delay) } catch { return }
            self?.connect()
        }
    }

    private func fail(_ connection: URLSessionWebSocketTask) {
        guard socket === connection else { return }
        resetConnection()
        editor?.roomAllowsEditing = false
        state = .failed
        heartbeat?.cancel()
    }

    private func resetConnection() {
        let connection = socket
        socket = nil
        cancelResponseDeadline()
        lastProbe = nil
        reader?.cancel(); reader = nil
        writer?.cancel(); writer = nil
        outgoing.removeAll()
        clearCarets()
        connection?.cancel(with: .goingAway, reason: nil)
    }

    private func cancelResponseDeadline() {
        responseDeadline?.cancel()
        responseDeadline = nil
    }

    // An open TCP connection can stop delivering frames without closing.
    // Time out both initial room admission and a missing WebSocket pong.
    private func requireResponse(from connection: URLSessionWebSocketTask, within timeout: Duration) {
        cancelResponseDeadline()
        responseDeadline = Task { @MainActor [weak self, weak connection] in
            do { try await Task.sleep(for: timeout) } catch { return }
            if let connection { self?.disconnected(connection) }
        }
    }

    private func probeConnection() {
        guard let connection = socket, responseDeadline == nil,
              lastProbe.map({ $0.duration(to: .now) >= .seconds(12) }) ?? true else { return }
        lastProbe = .now
        requireResponse(from: connection, within: .seconds(5))
        connection.sendPing { [weak self, weak connection] error in
            Task { @MainActor in
                guard let self, let connection, self.socket === connection, self.state == .synced else { return }
                if error != nil { self.disconnected(connection) }
                else { self.cancelResponseDeadline() }
            }
        }
    }

    private func receive(_ data: Data) throws {
        var frame = RoomFrame(data)
        guard frame.more, try frame.number() == 0 else { return }
        while frame.more {
            switch try frame.number() {
            case 0:
                let kind = try frame.number()
                let payload = try frame.payload()
                switch kind {
                case 0:
                    if hasLocalEdits, let update = replica.update(since: payload) { sendSync(1, update) }
                case 1, 2:
                    guard editor?.applyRemote(payload) == true else { throw RoomProtocolError.rejectedUpdate }
                    if kind == 1 {
                        guard let editor, editor.admitRoomPreview() else { throw RoomProtocolError.previewConflict }
                        if state == .connecting {
                            cancelResponseDeadline()
                            retryCount = 0
                            lastProbe = .now
                        }
                        admitted = true
                        editor.roomAllowsEditing = true
                        state = .synced
                        publishCaret()
                        sendPresence()
                    }
                default: throw RoomProtocolError.invalidFrame
                }
            case 1: receivePresence(try frame.payload())
            default: return
            }
        }
    }

    private func publishCaret() {
        guard let editor, admitted else { return }
        let position = editor.roomCaretPosition
        guard position != caretPosition else { return }
        caretPosition = position
        if state == .synced { sendPresence() }
    }

    private func presenceFrame(removing: Bool = false) -> Data? {
        guard admitted else { return nil }
        let value: Any
        if removing { value = NSNull() }
        else { value = caretPosition.map { ["hickoryRustCaret": Array($0)] } ?? [:] }
        guard let json = try? JSONSerialization.data(withJSONObject: value, options: .fragmentsAllowed) else { return nil }
        clock += 1
        var payload = RoomFrame()
        payload.put(1)
        payload.put(UInt64(replica.clientID))
        payload.put(clock)
        payload.put(json)
        var frame = RoomFrame()
        frame.put(0)
        frame.put(1)
        frame.put(payload.data)
        return frame.data
    }

    private func sendPresence() {
        if let frame = presenceFrame() {
            lastPresence = .now
            send(frame)
        }
    }

    private func receivePresence(_ data: Data) {
        var frame = RoomFrame(data)
        guard let count = try? frame.number(), count <= UInt64(data.count) else { return }
        for _ in 0..<count {
            guard let id = try? frame.number(), let client = UInt32(exactly: id),
                  let counter = try? frame.number(), let bytes = try? frame.payload() else { return }
            guard client != replica.clientID, let value = try? JSONSerialization.jsonObject(with: bytes, options: .fragmentsAllowed) else { continue }
            if let last = peers[client], counter < last.clock || (counter == last.clock && !(value is NSNull)) { continue }
            let raw = (value as? [String: Any])?["hickoryRustCaret"] as? [UInt8]
            let position = raw.flatMap { (1...64).contains($0.count) ? Data($0) : nil }
            peers[client] = Peer(clock: counter, lastSeen: .now, position: position)
            editor?.setPeerCaret(clientID: client, relativePosition: position)
        }
    }

    private func expireCarets() {
        let now = ContinuousClock.now
        for (client, var peer) in peers where peer.position != nil && peer.lastSeen.duration(to: now) >= .seconds(30) {
            peer.position = nil
            peers[client] = peer
            editor?.setPeerCaret(clientID: client, relativePosition: nil)
        }
    }

    private func clearCarets() {
        for client in peers.keys { editor?.setPeerCaret(clientID: client, relativePosition: nil) }
        peers.removeAll()
    }
}
#endif
</host:copy>

# Mount a bounded UIKit editing window

Give UIKit a small editable slice and translate its selection back to authored
UTF-16 positions. The application can seek directly to a distant line or
selection without sending the intervening text to TextKit. A seek that needs
another window replaces the local text. UIKit owns typing, selection and
marked text inside a window, and Undo follows source edits across windows.

UIKit paints revision-scoped styles into its existing text storage. Translate
only the intersecting source spans into the mounted window. Installing a style
can change line heights, so restore the source scroll anchor after painting.
Defer while UIKit owns marked text, and discard styles when an edit or a new
window revision makes their offsets stale.

A host can reserve space after a complete source paragraph. Measure its
last native caret rectangle after layout, keep paragraph spacing in the
same paint pass as text attributes, and restore the source viewport anchor
when the space changes. The document and UIKit text storage keep the exact
authored characters.

An inline preview gives the first source character a measured control glyph
and the remaining characters zero advance. Install the glyph delegate only
when a mounted formula needs it. Keep TextKit's character indices intact, so
the native editor still reads and edits the literal source. Selecting the
formula reveals its characters and restores ordinary layout for that range.
Publish inline slots and block spacing together so TextKit adjusts both in
one pass at the same viewport anchor. Ignore stale or identical measurements.
Query TextKit's glyph range at the viewport edges and convert it to source
UTF-16 before choosing inline renderers. An authored line can occupy many
wrapped rows. Include one row beyond each edge so a slot at the boundary
can settle after its measured width changes the wrap.

Attach lexical break ranges for the mounted part of each code region in the
current presentation. A serialized worker indexes authored code regions and
clips the protected intervals to the mounted slice. A window that starts
inside an oversized literal still uses the opener from the authored region.
TextKit consults those intervals alongside
its inline replacement rules. Native layout continues to own the visual
rows and marked text. If a viewport shift overtakes the worker, request the
settled window and restore the reading anchor when applying its result.

Widget edits use the same Rust mutation and history paths as source typing.
Build the replacement window and map the viewport anchor before accepting
the write, so a range that crosses a native window or scalar boundary can
fail without changing the buffer. Store whether the edit kept the viewport
so source Undo can return the bytes while the reader stays at the widget.

UIKit can accept a key through UIKeyInput without calling its delegate.
Offer the key to completion and pairing before handing it to UIKit.
When UIKit subsequently asks for delegate approval, keep the completion
decision from that same key. The copied and marked text paths stay
separate.

The UIKit host repaints the style runs in the current bounded window.
Font changes use the same source-relative viewport restoration as late
syntax styles, and wait for marked text to finish before painting.

<host:copy id="editor-swiftui-uikit">
#endif // os(macOS)
#if os(iOS)
private struct UIKitCodeWindow: Sendable {
    let scope: Range<Int>
    let visible: Range<Int>
}

private actor UIKitCodeWrapWorker {
    private var revision: RustEditorSnapshot?
    private var previous: (range: Range<Int>, index: LongCodeWrapIndex)?

    func runs(source: RustEditorSnapshot, windows: [UIKitCodeWindow], origin: Int) -> [Range<Int>] {
        if revision?.matches(source) != true {
            revision = source
            previous = nil
        }
        var result: [Range<Int>] = []
        for window in windows {
            guard !Task.isCancelled else { return [] }
            let scope = window.scope
            let index = previous?.range == scope ? previous?.index : LongCodeWrapIndex(source: source, range: scope)
            guard let index else { continue }
            previous = (scope, index)
            var local: [Range<Int>] = []
            withUnsafeMutablePointer(to: &local) { pointer in
                _ = hick_editor_code_wrap_visit_runs(index.handle, window.visible.lowerBound - scope.lowerBound,
                                                     window.visible.upperBound - scope.lowerBound, pointer) {
                    context, start, end in
                    guard let context else { return false }
                    context.assumingMemoryBound(to: [Range<Int>].self).pointee.append(start..<end)
                    return true
                }
            }
            let offset = scope.lowerBound - origin
            result += local.map { ($0.lowerBound + offset)..<($0.upperBound + offset) }
        }
        return result
    }
}

public struct RustEditor: UIViewRepresentable {
    private let surface: RustEditorSurface

    public init(surface: RustEditorSurface) { self.surface = surface }

    public func makeUIView(context: Context) -> UIView { surface.view }
    public func updateUIView(_ view: UIView, context: Context) {}
}

@MainActor
public final class RustEditorSurface: NSObject, UITextViewDelegate, UITextPasteDelegate {
    private static let targetUnits = 8_192
    private static let maximumUnits = 16_384
    private static let scrollWindowHistoryLimit = 16

    private let document: RustEditorDocument
    private let initialFont: UIFont
    private var sourceFont: UIFont?
    private var font: UIFont { sourceFont ?? initialFont }
    private let input = RustEditorTextView(frame: .zero, textContainer: nil)
    private let indicator = RustEditorScrollIndicator()
    private lazy var container = RustEditorContainer(editor: input, indicator: indicator)
    private var base: RustEditorSnapshot
    private var text = ""
    private var mountedUnits = 0
    private var origin = 0
    private var installed = false
    private var installing = false
    private var selectionIsMounted = false
    private var proposedInputEdit: RustEditorTextView.InputEdit?
    private var keepsDocumentEndVisible = false
    private var viewportSeek: ViewportAnchor?
    private var previousScrollWindows: [Range<Int>] = []
    private var undoEdits: [HistoryEdit] = []
    private var redoEdits: [HistoryEdit] = []
    private var styles: (index: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]])?
    private var occurrences: (source: RustEditorSnapshot, marks: [(NSRange, Bool)])?
    private var diagnosticMarks: (source: RustEditorSnapshot, marks: [(NSRange, Int)])?

    public func presentOccurrences(_ marks: [(NSRange, Bool)], in source: RustEditorSnapshot) {
        guard source.matches(base) else { return }
        occurrences = marks.isEmpty ? nil : (source, marks)
        refreshStyles()
    }

    public func presentDiagnosticMarks(_ marks: [(NSRange, Int)], in source: RustEditorSnapshot) {
        guard source.matches(base) else { return }
        let mapped = marks.filter { range, _ in
            range.location >= 0 && range.location < source.length &&
                range.length > 0 && range.length <= source.length - range.location
        }
        diagnosticMarks = mapped.isEmpty ? nil : (source, mapped)
        refreshStyles()
    }
    private var paintedStyles = false
    private var blockGaps: (source: RustEditorSnapshot, heights: [NSRange: CGFloat])?
    private var inlinePreviews: (source: RustEditorSnapshot, sizes: [NSRange: CGSize])?
    private let inlineLayout = RustInlineLayout()
    private let codeWrapWorker = UIKitCodeWrapWorker()
    private var codePresentation: (source: RustEditorSnapshot, lines: IndexSet)?
    private var codeRequestedRange: Range<Int>?
    private var codeRequest: UUID?
    private var codeTask: Task<Void, Never>?
    private var pendingCodeRuns: [Range<Int>]?
    private var stylePaintPending = false

    /// Let the host handle a committed caret gesture after admission and before native insertion.
    public var prepareSourceInput: ((NSRange, String) -> String?)?
    /// Offer committed typing and Backspace before the mounted input edits.
    public var handleTypedSourceInput: ((String?) -> Bool)?
    public var completionKeyAvailable: (() -> Bool)?
    public var handleCompletionKey: ((String) -> Bool)?
    /// Navigate an open host popup without passing arrows or Escape to source input.
    public var handleCompletionControl: ((String) -> Void)?
    /// Called after native and marked input settle, while the retained source
    /// still holds the bytes that preceded the edit.
    public var handleCommittedSourceInput: ((NSRange, String, NSRange) -> Bool)?
    public enum FieldCommand { case next, previous, finish }
    public var fieldCommandsAvailable: (() -> Bool)?
    public var handleFieldCommand: ((FieldCommand) -> Bool)?
    public var sourceForegroundColor: UIColor? { didSet { refreshStyles() } }

    /// Repaint the current text window without replacing its text or edit history.
    public func setSourceFont(_ value: UIFont) {
        guard value != font else { return }
        sourceFont = value
        refreshStyles()
    }
    public var sourceParagraphStyle: NSParagraphStyle? { didSet { refreshStyles() } }

    public var editor: UITextView { input }
    public var view: UIView { container }
    public var snapshot: RustEditorSnapshot { document.snapshot() }
    public var topVisibleSourceOffset: Int? { viewportAnchor()?.offset }
    public private(set) var sourceSelection = NSRange(location: 0, length: 0)
    public var isComposingText: Bool { input.hasMarkedInput }
    public var pasteboard = UIPasteboard.general
    public var permitsEdit: (() -> Bool)?
    public var didEdit: ((RustEditorSnapshot, NSRange) -> Void)?
    public var didSelect: ((NSRange) -> Void)?
    public var didLayoutViewport: (() -> Void)?

    #if HICKORY_EDITOR_COLLABORATION
    public var didProduceUpdate: ((Data) -> Void)?
    public var didApplyRemote: ((RustEditorSnapshot, NSRange) -> Void)?
    public var didChangeCaret: ((Data) -> Void)?
    private var peerCarets: [UInt32: Data] = [:]
    private var publishedCaret: Data?
    fileprivate var roomAllowsEditing = true
    private var roomDidProduceUpdate: ((Data) -> Void)?
    private var roomSelectionChanged: (() -> Void)?

    public convenience init?(replica: RustEditorReplica, font: UIFont = .monospacedSystemFont(ofSize: 14, weight: .regular)) {
        self.init(document: RustEditorDocument(replica: replica), font: font)
    }
    #endif

    public convenience init?(text: String, font: UIFont = .monospacedSystemFont(ofSize: 14, weight: .regular)) {
        guard let document = RustEditorDocument(text) else { return nil }
        self.init(document: document, font: font)
    }

    public convenience init?(snapshot: RustEditorSnapshot, font: UIFont = .monospacedSystemFont(ofSize: 14, weight: .regular)) {
        guard let document = RustEditorDocument(snapshot: snapshot) else { return nil }
        self.init(document: document, font: font)
    }

    private init?(document: RustEditorDocument, font: UIFont) {
        self.document = document
        self.initialFont = font
        base = document.snapshot()
        super.init()
        input.surface = self
        inlineLayout.admitsCodeRuns = { [weak input] in input?.hasMarkedInput == false }
        input.font = font
        input.showsVerticalScrollIndicator = false
        input.autocorrectionType = .no
        input.smartQuotesType = .no
        input.smartDashesType = .no
        input.delegate = self
        input.pasteDelegate = self
        input.revealInputSelection = { [weak self] in
            guard let self else { return false }
            return self.selectionIsMounted || self.showSelection(self.sourceSelection)
        }
        input.didUnmark = { [weak self] in
            self?.proposedInputEdit = nil
            self?.commitInput()
            if self?.stylePaintPending == true { self?.refreshStyles() }
            self?.requestCodeRuns()
            self?.applyPendingCodeRuns()
        }
        #if HICKORY_EDITOR_COLLABORATION
        input.didChangeMarkedInput = { [weak self] in self?.container.setNeedsLayout() }
        #endif
        input.history.canReplay = { [weak self] redo in self?.canReplay(redo: redo) == true }
        input.history.replay = { [weak self] redo in self?.replay(redo: redo) }
        indicator.seek = { [weak self] fraction in _ = self?.scroll(toDocumentFraction: fraction) }
        container.resizeEditor = { [weak self] frame in self?.resizeMountedEditor(to: frame) }
        container.didLayout = { [weak self] in
            self?.restoreSeekIfNeeded()
            self?.requestCodeRuns()
            self?.applyPendingCodeRuns()
            self?.refreshDocumentIndicator()
            #if HICKORY_EDITOR_COLLABORATION
            self?.refreshPeerCarets()
            #endif
            self?.didLayoutViewport?()
        }
        guard showSelection(sourceSelection) else { return nil }
    }

    @discardableResult
    public func presentStyles(_ index: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]]) -> Bool {
        guard index.source.matches(base), index.lastPaletteIndex < palette.count else { return false }
        styles = index.spans.isEmpty ? nil : (index, palette)
        refreshStyles()
        return true
    }

    private var authoredRanges: (source: RustEditorSnapshot, ranges: [Range<Int>])?

    public func presentAuthorship(_ ranges: [Range<Int>], in snapshot: RustEditorSnapshot) {
        guard snapshot.matches(base) else { return }
        if let current = authoredRanges, current.source.matches(snapshot), current.ranges == ranges { return }
        if authoredRanges == nil && ranges.isEmpty { return }
        authoredRanges = ranges.isEmpty ? nil : (snapshot, ranges)
        refreshStyles()
    }

    public var mountedSourceRange: Range<Int> { origin..<(origin + mountedUnits) }

    /// Let TextKit use revision-bound lexical restrictions for authored code lines.
    @discardableResult
    public func presentCodeLines(_ lines: IndexSet, in source: RustEditorSnapshot) -> Bool {
        guard source.matches(base) else { return false }
        if codePresentation?.source.matches(source) == true && codePresentation?.lines == lines { return true }
        cancelCodeRuns()
        codePresentation = lines.isEmpty ? nil : (source, lines)
        requestCodeRuns()
        return true
    }

    private func cancelCodeRuns() {
        codeTask?.cancel()
        codeTask = nil
        codeRequestedRange = nil
        codeRequest = nil
        pendingCodeRuns = nil
    }

    private func requestCodeRuns() {
        guard let presentation = codePresentation, presentation.source.matches(base) else {
            codePresentation = nil
            if codeRequestedRange != nil || !inlineLayout.codeRuns.isEmpty {
                cancelCodeRuns()
                if !input.hasMarkedInput { inlineLayout.updateCodeRuns([], in: input.layoutManager) }
            }
            return
        }
        let mounted = mountedSourceRange
        guard !mounted.isEmpty, codeRequestedRange != mounted,
              let first = base.line(at: mounted.lowerBound),
              let last = base.line(at: mounted.upperBound) else { return }
        cancelCodeRuns()
        if !input.hasMarkedInput { inlineLayout.updateCodeRuns([], in: input.layoutManager) }
        codeRequestedRange = mounted
        var windows: [UIKitCodeWindow] = []
        for lines in presentation.lines.rangeView {
            if lines.upperBound <= first { continue }
            if lines.lowerBound > last { break }
            guard let low = base.line(lines.lowerBound)?.lowerBound,
                  let high = base.line(min(lines.upperBound, base.lineCount) - 1)?.upperBound
            else { continue }
            let visible = mounted.clamped(to: low..<high)
            if !visible.isEmpty { windows.append(UIKitCodeWindow(scope: low..<high, visible: visible)) }
        }
        guard !windows.isEmpty else { return }
        let source = base, worker = codeWrapWorker, request = UUID()
        codeRequest = request
        codeTask = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(35))
            guard !Task.isCancelled else { return }
            let runs = await worker.runs(source: source, windows: windows, origin: mounted.lowerBound)
            guard !Task.isCancelled, let self, self.codeRequest == request else { return }
            self.codeTask = nil
            guard self.mountedSourceRange == mounted, source.matches(self.base), source.matches(self.document.snapshot())
            else {
                self.requestCodeRuns()
                return
            }
            self.pendingCodeRuns = runs
            self.applyPendingCodeRuns()
        }
    }

    private func applyPendingCodeRuns() {
        guard !installing, !input.hasMarkedInput, let runs = pendingCodeRuns else { return }
        pendingCodeRuns = nil
        let anchor = viewportSeek ?? viewportAnchor()
        installing = true
        defer { installing = false }
        inlineLayout.updateCodeRuns(runs, in: input.layoutManager)
        if let anchor { restoreViewport(anchor) }
        container.setNeedsLayout()
    }

    /// TextKit rows in and immediately beside the viewport, in source UTF-16 units.
    public func visibleInlineSourceRange() -> Range<Int>? {
        guard installed, !input.hasMarkedInput, mountedUnits > 0, !input.bounds.isEmpty else { return nil }
        let inset = input.textContainerInset
        let lineHeight = ceil(font.lineHeight)
        let viewport = input.bounds.offsetBy(dx: -inset.left, dy: -inset.top).insetBy(dx: 0, dy: -lineHeight)
        let manager = input.layoutManager
        let glyphs = manager.glyphRange(forBoundingRect: viewport, in: input.textContainer)
        guard glyphs.location != NSNotFound, glyphs.length > 0 else { return nil }
        let characters = manager.characterRange(forGlyphRange: glyphs, actualGlyphRange: nil)
        guard characters.location < mountedUnits,
              characters.length <= mountedUnits - characters.location else { return nil }
        let start = origin + characters.location
        return start..<(start + characters.length)
    }

    public func presentInlinePreviews(_ sizes: [NSRange: CGSize], in source: RustEditorSnapshot) {
        updatePreviewGeometry(inlineSizes: sizes, in: source)
    }

    public func presentRichPreviews(blockHeights: [NSRange: CGFloat], inlineSizes: [NSRange: CGSize],
                                    in source: RustEditorSnapshot) {
        updatePreviewGeometry(blockHeights: blockHeights, inlineSizes: inlineSizes, in: source)
    }

    private func updatePreviewGeometry(blockHeights: [NSRange: CGFloat]? = nil,
                                       inlineSizes: [NSRange: CGSize]? = nil, in source: RustEditorSnapshot) {
        guard source.matches(base) else { return }
        var changed = false
        if let blockHeights, !blockHeights.isEmpty || blockGaps != nil,
           blockGaps?.heights != blockHeights || blockGaps?.source.matches(base) != true {
            blockGaps = blockHeights.isEmpty ? nil : (source, blockHeights)
            changed = true
        }
        if let inlineSizes, !inlineSizes.isEmpty || inlinePreviews != nil,
           inlinePreviews?.sizes != inlineSizes || inlinePreviews?.source.matches(base) != true {
            inlinePreviews = inlineSizes.isEmpty ? nil : (source, inlineSizes)
            changed = true
        }
        if changed { refreshStyles() }
    }

    private func mountedInlineSlots() -> [NSRange: CGSize] {
        guard let inlinePreviews, inlinePreviews.source.matches(base) else { return [:] }
        var slots: [NSRange: CGSize] = [:]
        for (range, size) in inlinePreviews.sizes {
            guard range.location >= origin, range.location < mountedSourceRange.upperBound, range.length > 0,
                  range.length <= mountedSourceRange.upperBound - range.location,
                  size.width.isFinite, size.height.isFinite, size.width > 0, size.height > 0 else { continue }
            if sourceSelection.length == 0 {
                if NSLocationInRange(sourceSelection.location, range) { continue }
            } else if NSIntersectionRange(sourceSelection, range).length > 0 { continue }
            slots[NSRange(location: range.location - origin, length: range.length)] = size
        }
        return slots
    }

    public func inlinePreviewFrame(for range: NSRange) -> CGRect? {
        guard !input.hasMarkedInput, range.location >= origin else { return nil }
        let local = NSRange(location: range.location - origin, length: range.length)
        guard let size = inlineLayout.slots[local] else { return nil }
        let manager = input.layoutManager
        manager.ensureLayout(forCharacterRange: local)
        let glyph = manager.glyphIndexForCharacter(at: local.location)
        let line = manager.lineFragmentRect(forGlyphAt: glyph, effectiveRange: nil)
        let position = manager.location(forGlyphAt: glyph)
        return CGRect(x: input.textContainerInset.left + line.minX + position.x,
                      y: input.textContainerInset.top + line.minY + (line.height - size.height) / 2,
                      width: size.width, height: size.height)
    }

    private func refreshInlineSelection() {
        if inlinePreviews != nil, inlineLayout.slots != mountedInlineSlots() { refreshStyles() }
    }

    /// Commit a native widget edit without moving focus to the underlying text view.
    @discardableResult
    public func replaceFromWidget(_ range: Range<Int>, in source: RustEditorSnapshot,
                                  with replacement: String, selection: NSRange) -> Bool {
        guard range.lowerBound >= origin, range.upperBound <= mountedSourceRange.upperBound else { return false }
        return replaceSource(range, in: source, with: replacement, selection: selection, keepingViewport: true)
    }

    /// Commit source-relative ranges together, including matches outside the mounted text.
    @discardableResult
    public func replaceBatch(
        _ edits: [EditorReplacement], in source: RustEditorSnapshot, selection: NSRange? = nil,
        keepingViewport: Bool = false, onReplay: ((Bool) -> Void)? = nil
    ) -> Bool {
        guard !installing, !input.hasMarkedInput, editingAllowed, source.matches(base), !edits.isEmpty else { return false }
        var forward: [EditorReplacement] = [], inverse: [EditorReplacement] = []
        var through = 0, shift = 0
        for edit in edits {
            guard edit.range.lowerBound >= through, edit.range.upperBound <= base.length,
                  let removed = base.string(in: edit.range) else { return false }
            through = edit.range.upperBound
            if removed.utf8.elementsEqual(edit.text.utf8) { continue }
            let (start, startOverflow) = edit.range.lowerBound.addingReportingOverflow(shift)
            let (end, endOverflow) = start.addingReportingOverflow(edit.text.utf16.count)
            guard !startOverflow, !endOverflow, start >= 0 else { return false }
            forward.append(edit)
            inverse.append(EditorReplacement(range: start..<end, text: removed))
            shift = end - edit.range.upperBound
        }
        guard let first = inverse.first else { return selection.map(showSelection) ?? true }
        let before = sourceSelection
        return commitBatch(forward, selecting: selection ?? NSRange(location: first.range.upperBound, length: 0),
                           advancePastCRLF: selection == nil, keepingViewport: keepingViewport) { after in
            self.recordLocalHistory(.batch(SourceBatch(forward: forward, inverse: inverse, before: before, after: after,
                                                      keepsViewport: keepingViewport, onReplay: onReplay)))
        }
    }

    private func commitBatch(_ edits: [EditorReplacement], selecting preferred: NSRange,
                             advancePastCRLF: Bool = false, keepingViewport: Bool = false,
                             record: (NSRange) -> Void) -> Bool {
        // A temporary plain document shares this snapshot's rope. Determine the
        // new window and selection before publishing any edit to the live document.
        guard let plan = RustEditorDocument(snapshot: base), plan.replace(edits, in: plan.snapshot()) != nil else { return false }
        let preview = plan.snapshot()
        var selection = preferred
        if advancePastCRLF, selection.location < preview.length,
           !Self.isWindowBoundary(selection.location, in: preview) { selection.location += 1 }
        guard selection.location >= 0, selection.length >= 0, selection.location <= preview.length,
              selection.length <= preview.length - selection.location,
              Self.isWindowBoundary(selection.location, in: preview),
              Self.isWindowBoundary(NSMaxRange(selection), in: preview) else { return false }
        let target = selection.length > Self.maximumUnits ? NSRange(location: selection.location, length: 0) : selection
        guard let window = Self.window(around: target, in: preview) else { return false }
        let anchor = keepingViewport ? replacementViewport(edits, in: preview, from: viewportSeek) : nil
        let visibleAnchor: ViewportAnchor? = anchor.flatMap {
            (window.start...(window.start + window.text.utf16.count)).contains($0.offset) ? $0 : nil
        }

        #if HICKORY_EDITOR_COLLABORATION
        let update: Data
        if document.replica != nil {
            guard let packed = document.replace(edits, in: base) else { return false }
            update = packed
        } else {
            guard document.synchronize(preview, in: base) else { return false }
            update = Data()
        }
        #else
        guard document.synchronize(preview, in: base) else { return false }
        #endif
        record(selection)
        clearViewportSeek()
        base = snapshot
        origin = window.start
        text = window.text
        installText(selection: selection, anchor: visibleAnchor, explicitSeek: visibleAnchor != nil)
        if visibleAnchor == nil, selection.length <= Self.maximumUnits { revealInputSelection(selection) }
        didEdit?(base, selection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty {
            roomDidProduceUpdate?(update)
            didProduceUpdate?(update)
        }
        publishLocalCaret()
        #endif
        return true
    }

    private func replaceSource(_ range: Range<Int>, in source: RustEditorSnapshot, with replacement: String,
                               selection: NSRange, keepingViewport: Bool) -> Bool {
        guard !installing, !input.hasMarkedInput, editingAllowed, source.matches(base),
              let removed = base.string(in: range),
              let next = replacementWindow(range, with: replacement, selection: selection, keepingViewport: keepingViewport),
              let update = document.replace(range, in: base, with: replacement) else { return false }
        recordLocalHistory(.single(SourceEdit(start: range.lowerBound, removed: removed, inserted: replacement,
                                              before: sourceSelection, after: selection, keepsViewport: keepingViewport)))
        base = snapshot
        origin = next.start
        text = next.text
        installText(selection: selection, anchor: next.anchor)
        if !keepingViewport { revealInputSelection(selection) }
        didEdit?(base, selection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty {
            roomDidProduceUpdate?(update)
            didProduceUpdate?(update)
        }
        publishLocalCaret()
        #endif
        return true
    }

    private func replacementViewport(_ edits: [EditorReplacement], in preview: RustEditorSnapshot,
                                     from retained: ViewportAnchor? = nil) -> ViewportAnchor? {
        guard let old = retained ?? viewportAnchor() else { return nil }
        var offset = old.offset
        for edit in edits {
            if old.offset >= edit.range.upperBound {
                offset += edit.text.utf16.count - edit.range.count
            } else {
                if old.offset > edit.range.lowerBound { offset -= old.offset - edit.range.lowerBound }
                break
            }
        }
        if !Self.isWindowBoundary(offset, in: preview) { offset -= 1 }
        return ViewportAnchor(offset: offset, displacement: old.displacement)
    }

    private func replacementWindow(_ range: Range<Int>, with replacement: String,
                                   selection: NSRange, keepingViewport: Bool,
                                   retainingMountedWindow: Bool = false) -> (start: Int, text: String, anchor: ViewportAnchor?)? {
        guard let preview = base.replacing(range, with: replacement),
              selection.location >= 0, selection.length >= 0, selection.location <= preview.length,
              selection.length <= preview.length - selection.location,
              Self.isWindowBoundary(selection.location, in: preview),
              Self.isWindowBoundary(NSMaxRange(selection), in: preview) else { return nil }
        let anchor = keepingViewport ? replacementViewport([EditorReplacement(range: range, text: replacement)], in: preview) : nil
        let boundedSelection = selection.length > Self.maximumUnits ? NSRange(location: selection.location, length: 0) : selection
        let target = anchor.map { NSRange(location: $0.offset, length: 0) } ?? boundedSelection
        if retainingMountedWindow, mountedSourceRange.lowerBound <= range.lowerBound,
           range.upperBound <= mountedSourceRange.upperBound {
            let nextUnits = mountedUnits - range.count + replacement.utf16.count
            if nextUnits <= Self.maximumUnits, target.location >= origin,
               NSMaxRange(target) <= origin + nextUnits,
               Self.isWindowBoundary(origin, in: preview),
               Self.isWindowBoundary(origin + nextUnits, in: preview),
               let retained = preview.string(in: origin..<(origin + nextUnits)) {
                return (origin, retained, anchor)
            }
        }
        guard let window = Self.window(around: target, in: preview) else { return nil }
        return (window.start, window.text, anchor)
    }

    /// Reserve space after authored paragraphs without inserting characters.
    public func presentBlockGaps(_ heights: [NSRange: CGFloat], in source: RustEditorSnapshot) {
        updatePreviewGeometry(blockHeights: heights, in: source)
    }

    public func blockPreviewFrame(after sourceRange: NSRange, height: CGFloat) -> CGRect? {
        guard !input.hasMarkedInput, let paragraph = blockParagraph(after: sourceRange) else { return nil }
        let units = text as NSString
        var end = NSMaxRange(paragraph)
        while end > paragraph.location, [10, 13].contains(units.character(at: end - 1)) { end -= 1 }
        guard let position = input.position(from: input.beginningOfDocument, offset: end) else { return nil }
        let caret = input.caretRect(for: position)
        let inset = input.textContainerInset
        return CGRect(x: inset.left, y: caret.maxY + 4,
                      width: max(0, input.bounds.width - inset.left - inset.right), height: height)
    }

    private func blockParagraph(after range: NSRange) -> NSRange? {
        guard range.location >= origin, range.location < mountedSourceRange.upperBound, range.length > 0,
              range.length <= mountedSourceRange.upperBound - range.location else { return nil }
        let last = NSMaxRange(range) - origin - 1
        let units = text as NSString
        let paragraph = units.paragraphRange(for: NSRange(location: last, length: 1))
        let end = NSMaxRange(paragraph)
        guard end < mountedUnits || mountedSourceRange.upperBound == base.length ||
              [10, 13].contains(units.character(at: end - 1)),
              units.substring(with: NSRange(location: last + 1, length: end - last - 1))
                .trimmingCharacters(in: .whitespacesAndNewlines).isEmpty else { return nil }
        return paragraph
    }

    private func refreshStyles() {
        stylePaintPending = input.hasMarkedInput
        guard !stylePaintPending, !installing,
              paintedStyles || sourceFont != nil || sourceForegroundColor != nil || sourceParagraphStyle != nil || styles != nil || occurrences != nil || diagnosticMarks != nil || blockGaps != nil || inlinePreviews != nil else { return }
        previousScrollWindows.removeAll()
        let anchor = viewportSeek ?? viewportAnchor()
        // Late block measurements can increase the height after a seek has
        // already clamped to the bottom of the document.
        let top = -input.adjustedContentInset.top
        if mountedSourceRange.upperBound == base.length,
           input.contentOffset.y > top, input.contentOffset.y >= maximumViewportY - 1 {
            keepsDocumentEndVisible = true
        }
        let selected = input.selectedTextRange == nil ? nil : input.selectedRange
        installing = true
        defer { installing = false }
        paintMountedStyles()
        if let selected, input.selectedRange != selected { input.selectedRange = selected }
        if let anchor { restoreViewport(anchor) }
        container.setNeedsLayout()
    }

    private func paintMountedStyles() {
        requestCodeRuns()
        if let styles, !styles.index.source.matches(base) { self.styles = nil }
        if let blockGaps, !blockGaps.source.matches(base) { self.blockGaps = nil }
        if let inlinePreviews, !inlinePreviews.source.matches(base) { self.inlinePreviews = nil }
        let slots = mountedInlineSlots()
        if !slots.isEmpty || !inlineLayout.slots.isEmpty {
            inlineLayout.update(slots, in: input.layoutManager)
        }
        guard paintedStyles || sourceFont != nil || sourceForegroundColor != nil || sourceParagraphStyle != nil || styles != nil || occurrences != nil || diagnosticMarks != nil || blockGaps != nil || inlinePreviews != nil else { return }
        let storage = input.textStorage
        var plain: [NSAttributedString.Key: Any] = [.font: font, .foregroundColor: sourceForegroundColor ?? UIColor.label]
        if let sourceParagraphStyle { plain[.paragraphStyle] = sourceParagraphStyle }
        storage.beginEditing()
        storage.setAttributes(plain, range: NSRange(location: 0, length: storage.length))
        if let styles {
            styles.index.visitStyles(start: origin, length: storage.length, destination: 0) { paletteIndex, range in
                storage.addAttributes(styles.palette[paletteIndex], range: range)
            }
        }
        for (range, height) in blockGaps?.heights ?? [:] where height.isFinite && height > 0 {
            guard let paragraph = blockParagraph(after: range) else { continue }
            let style = sourceParagraphStyle?.mutableCopy() as? NSMutableParagraphStyle ?? NSMutableParagraphStyle()
            style.paragraphSpacing = height + 8
            storage.addAttribute(.paragraphStyle, value: style, range: paragraph)
        }
        if let authoredRanges, authoredRanges.source.matches(base), input.markedTextRange == nil {
            for range in authoredRanges.ranges where range.lowerBound < origin + storage.length && origin < range.upperBound {
                let from = max(origin, range.lowerBound), to = min(origin + storage.length, range.upperBound)
                let target = NSRange(location: from - origin, length: to - from)
                var colors: [(NSRange, UIColor)] = []
                storage.enumerateAttribute(.foregroundColor, in: target) { value, part, _ in
                    if let color = value as? UIColor { colors.append((part, color)) }
                }
                for (part, color) in colors {
                    storage.addAttribute(.foregroundColor, value: color.withAlphaComponent(color.cgColor.alpha * 0.76), range: part)
                }
            }
        }
        if let occurrences, occurrences.source.matches(base) {
            for (range, write) in occurrences.marks {
                let from = max(origin, range.location), to = min(origin + storage.length, NSMaxRange(range))
                guard from < to else { continue }
                storage.addAttribute(.backgroundColor, value: UIColor.systemBlue.withAlphaComponent(write ? 0.28 : 0.15),
                                     range: NSRange(location: from - origin, length: to - from))
            }
        }
        if let diagnosticMarks, diagnosticMarks.source.matches(base), input.markedTextRange == nil {
            let style = NSUnderlineStyle.single.rawValue | NSUnderlineStyle.patternDot.rawValue
            for (range, severity) in diagnosticMarks.marks {
                let from = max(origin, range.location), to = min(origin + storage.length, NSMaxRange(range))
                guard from < to else { continue }
                let color: UIColor = severity == 1 ? .systemRed : severity == 2 ? .systemOrange : .secondaryLabel
                storage.addAttributes([.underlineStyle: style, .underlineColor: color],
                                      range: NSRange(location: from - origin, length: to - from))
            }
        }
        for range in slots.keys { storage.addAttribute(.foregroundColor, value: UIColor.clear, range: range) }
        storage.endEditing()
        input.typingAttributes = plain
        paintedStyles = sourceForegroundColor != nil || sourceParagraphStyle != nil || styles != nil || occurrences != nil || diagnosticMarks != nil || blockGaps != nil || inlinePreviews != nil
        stylePaintPending = false
    }

    @discardableResult
    public func showLine(_ line: Int) -> Bool {
        guard let range = snapshot.line(line) else { return false }
        return showSelection(NSRange(location: range.lowerBound, length: 0))
    }

    fileprivate var usesSourceSelectAll: Bool { base.length > mountedUnits }
    fileprivate var hasLargeSelection: Bool { sourceSelection.length > Self.maximumUnits }

    private var projectedLargeSelection: NSRange? {
        guard hasLargeSelection else { return nil }
        let lower = max(origin, sourceSelection.location), upper = min(origin + mountedUnits, NSMaxRange(sourceSelection))
        return lower < upper ? NSRange(location: lower - origin, length: upper - lower) : nil
    }

    fileprivate func selectDocument() {
        guard !installing, !input.hasMarkedInput, base.matches(snapshot) else { return }
        let selection = NSRange(location: 0, length: base.length)
        if selection.length <= Self.maximumUnits { _ = showSelection(selection); return }
        clearViewportSeek()
        installing = true
        sourceSelection = selection
        selectionIsMounted = false
        input.selectedRange = NSRange(location: 0, length: mountedUnits)
        installing = false
        refreshInlineSelection()
        didSelect?(selection)
        #if HICKORY_EDITOR_COLLABORATION
        publishLocalCaret()
        #endif
    }

    fileprivate func copyLargeSelection(cutting: Bool = false) {
        let source = snapshot
        guard hasLargeSelection, !input.hasMarkedInput, source.matches(base),
              !cutting || editingAllowed,
              let selected = source.string(in: sourceSelection.location..<NSMaxRange(sourceSelection)) else { return }
        if cutting, !replaceLargeSelection(with: "") { return }
        pasteboard.string = selected
    }

    @discardableResult
    fileprivate func replaceLargeSelection(with replacement: String) -> Bool {
        guard hasLargeSelection else { return false }
        let start = sourceSelection.location
        return replaceSource(start..<NSMaxRange(sourceSelection), in: base, with: replacement,
                             selection: NSRange(location: start + replacement.utf16.count, length: 0), keepingViewport: false)
    }

    @discardableResult
    public func showSelection(_ selection: NSRange) -> Bool {
        let current = snapshot
        guard !input.hasMarkedInput, selection.location >= 0, selection.location <= current.length,
              selection.length >= 0, selection.length <= current.length - selection.location,
              selection.length <= Self.maximumUnits else { return false }
        let start = selection.location, end = start + selection.length
        guard Self.isWindowBoundary(start, in: current), Self.isWindowBoundary(end, in: current) else { return false }
        if !installed || !base.matches(current) || start < origin || end > origin + mountedUnits {
            guard let window = Self.window(around: selection, in: current) else { return false }
            base = current
            text = window.text
            origin = window.start
            installText(selection: selection)
        }
        revealInputSelection(selection)
        didSelect?(selection)
        #if HICKORY_EDITOR_COLLABORATION
        publishLocalCaret()
        #endif
        return true
    }

    private func revealInputSelection(_ selection: NSRange) {
        clearViewportSeek()
        sourceSelection = selection
        refreshInlineSelection()
        installing = true
        defer { installing = false }
        selectionIsMounted = true
        let local = NSRange(location: selection.location - origin, length: selection.length)
        if input.selectedRange != local { input.selectedRange = local }
        input.scrollRangeToVisible(local)
        container.setNeedsLayout()
    }

    /// Adopt a workspace revision in the mounted text view.
    @discardableResult
    public func synchronize(source: String, selection: NSRange) -> Bool {
        guard let incoming = RustEditorDocument(source) else { return false }
        return synchronize(source: incoming.snapshot(), selection: selection)
    }

    @discardableResult
    public func synchronize(source: RustEditorSnapshot, selection: NSRange) -> Bool {
        func boundary(_ offset: Int) -> Int {
            let bounded = min(max(0, offset), source.length)
            return Self.isWindowBoundary(bounded, in: source) ? bounded : bounded - 1
        }
        let first = boundary(selection.location)
        let last = boundary(first + min(max(0, selection.length), Self.maximumUnits))
        let next = NSRange(location: first, length: max(0, last - first))
        guard let window = Self.window(around: next, in: source),
              document.synchronize(source, in: base) else { return false }
        undoEdits.removeAll()
        redoEdits.removeAll()
        base = snapshot
        origin = window.start
        text = window.text
        installText(selection: next)
        revealInputSelection(next)
        return true
    }

    private static func window(around selection: NSRange, in source: RustEditorSnapshot) -> (start: Int, text: String)? {
        guard let range = windowRange(around: selection, in: source), let slice = source.string(in: range) else { return nil }
        return (range.lowerBound, slice)
    }

    private static func windowRange(around selection: NSRange, in source: RustEditorSnapshot) -> Range<Int>? {
        let start = selection.location, end = NSMaxRange(selection)
        let limit = max(targetUnits, selection.length)
        var lower = max(0, max(end - limit, start - limit / 3))
        var upper = lower + min(limit, source.length - lower)
        if !isWindowBoundary(lower, in: source) { lower += 1 }
        if let line = source.line(at: lower), let next = source.line(line + 1)?.lowerBound,
           source.line(line)?.lowerBound != lower, next <= start {
            lower = next
        }
        if !isWindowBoundary(upper, in: source) { upper -= 1 }
        guard lower <= start, upper >= end else { return nil }
        return lower..<upper
    }

    private static func isWindowBoundary(_ offset: Int, in source: RustEditorSnapshot) -> Bool {
        guard source.line(at: offset) != nil else { return false }
        return offset == 0 || offset == source.length || source.string(in: (offset - 1)..<(offset + 1)) != "\r\n"
    }

    private func installText(selection: NSRange, anchor: ViewportAnchor? = nil, explicitSeek: Bool = false,
                             scrolling: Bool = false, replacingMounted edit: (range: NSRange, text: String)? = nil) {
        installed = true
        installing = true
        proposedInputEdit = nil
        if !scrolling { previousScrollWindows.removeAll() }
        clearViewportSeek()
        defer { installing = false }
        if input.hasMarkedInput { input.unmarkText() }
        if !inlineLayout.codeRuns.isEmpty &&
            (codeRequestedRange != origin..<(origin + text.utf16.count) || codePresentation?.source.matches(base) != true) {
            inlineLayout.updateCodeRuns([], in: input.layoutManager)
        }
        if !inlineLayout.slots.isEmpty { inlineLayout.update([:], in: input.layoutManager) }
        if let edit {
            input.textStorage.replaceCharacters(in: edit.range, with: edit.text)
        } else {
            input.text = text
            paintedStyles = false
        }
        mountedUnits = text.utf16.count
        sourceSelection = selection
        paintMountedStyles()
        selectionIsMounted = selection.location >= origin && NSMaxRange(selection) <= origin + mountedUnits
        if selectionIsMounted {
            input.selectedRange = NSRange(location: selection.location - origin, length: selection.length)
        } else if let clipped = projectedLargeSelection {
            input.selectedRange = clipped
        } else {
            input.selectedTextRange = nil
        }
        if let anchor { restoreViewport(anchor, explicitSeek: explicitSeek) }
        container.setNeedsLayout()
    }
</host:copy>

When the viewport nears a window edge, take an authored position from the
visible row and remember its vertical position. Replace the slice with an
overlapping one and use TextKit's geometry for the same position to restore
the viewport. Start the slice at a full authored line when possible so the
shared rows wrap from the same column. When advancing inside an oversized
authored line, start at a wrapped row that UIKit already laid out within the
shared text. Remember a bounded set of preceding source ranges so reversing
the scroll can return to the same wrapped rows. A previous range must still
cover the visible text. Edits, resizes, and new presentation retire the ranges.
Keep an offscreen selection in source coordinates.
Typing reveals it before editing, and a native selection within
the window can set a new caret. An active IME mark defers window replacement.
Retain the authored target of an explicit seek through UIKit's layout passes.
Native wrapping or late rich content can move the requested row after the
initial scroll. When a seek clamps at the document end, keep the end visible
while the requested row still fits there. If late layout would hide that row
above the bottom viewport, restore the requested source anchor. A new
selection, edit, drag or window supersedes the seek.
During an ordinary width change, capture the current reading position before
assigning the new UIKit frame. Restore its vertical inset using the reflowed
row while leaving the native text, source window and selection in place.
An explicit seek retains its own anchor, and marked input stays with UIKit.

<host:copy id="editor-swiftui-uikit-scroll">
    private struct ViewportAnchor {
        let offset: Int
        let displacement: CGFloat
    }

    public func visibleSourceRows() -> [(line: Int, y: CGFloat, height: CGFloat)] {
        guard !input.hasMarkedInput, let top = viewportAnchor()?.offset,
              let bottom = viewportAnchor(at: max(0, input.bounds.height - 2))?.offset,
              let first = base.line(at: top), let last = base.line(at: bottom), first <= last else { return [] }
        return (first...last).compactMap { line in
            guard let start = base.line(line)?.lowerBound, (origin...origin + mountedUnits).contains(start),
                  let position = input.position(from: input.beginningOfDocument, offset: start - origin) else { return nil }
            let rect = input.caretRect(for: position)
            let y = rect.minY - input.contentOffset.y
            guard rect.height > 0, y + rect.height > 0, y < input.bounds.height else { return nil }
            return (line, y, rect.height)
        }
    }

    private func viewportAnchor(at insetY: CGFloat = 0) -> ViewportAnchor? {
        guard installed, input.bounds.width > 0, input.bounds.height > 0 else { return nil }
        let point = CGPoint(x: input.textContainerInset.left + input.textContainer.lineFragmentPadding,
                            y: max(input.textContainerInset.top, input.contentOffset.y + insetY + 1))
        guard let position = input.closestPosition(to: point) else { return nil }
        let local = input.offset(from: input.beginningOfDocument, to: position)
        guard local >= 0, local <= mountedUnits else { return nil }
        return ViewportAnchor(offset: origin + local, displacement: input.caretRect(for: position).minY - input.contentOffset.y)
    }

    private func resizeMountedEditor(to frame: CGRect) {
        if input.bounds.width != frame.width { previousScrollWindows.removeAll() }
        guard !installing, !input.hasMarkedInput, input.bounds.width != frame.width,
              viewportSeek == nil, !keepsDocumentEndVisible, let anchor = viewportAnchor() else {
            input.frame = frame
            return
        }
        // UIKit may notify its scroll delegate during reflow. The old window
        // must remain mounted until the saved source position is restored.
        installing = true
        defer { installing = false }
        input.frame = frame
        restoreViewport(anchor)
    }

    public func scrollViewDidScroll(_ scrollView: UIScrollView) {
        guard scrollView === input, !installing, !input.hasMarkedInput, input.window != nil else { return }
        defer { container.setNeedsLayout() }
        guard viewportSeek == nil else { return }
        let height = input.bounds.height
        let inset = input.adjustedContentInset
        let threshold = height / 2
        let oldEnd = origin + mountedUnits
        let lead = origin > 0 && input.contentOffset.y + inset.top < threshold
        let trail = oldEnd < base.length && input.contentSize.height + inset.bottom - input.bounds.maxY < threshold
        guard height > 0, lead || trail, input.text?.utf8.elementsEqual(text.utf8) == true,
              let anchor = viewportAnchor(),
              let proposed = Self.windowRange(around: NSRange(location: anchor.offset, length: 0), in: base) else { return }
        let previous = lead ? leadingWindow(with: anchor) : nil
        let window = previous ?? (trail ? trailingWindow(proposed, with: anchor) : proposed)
        guard lead && window.lowerBound < origin || trail && window.upperBound > oldEnd,
              let literal = base.string(in: window) else { return }
        if previous != nil {
            previousScrollWindows.removeLast()
        } else if window.lowerBound > origin, window.lowerBound < oldEnd,
                  let row = base.line(at: window.lowerBound), let authored = base.line(row),
                  authored.lowerBound < window.lowerBound {
            if previousScrollWindows.count == Self.scrollWindowHistoryLimit { previousScrollWindows.removeFirst() }
            previousScrollWindows.append(mountedSourceRange)
        } else {
            previousScrollWindows.removeAll()
        }
        origin = window.lowerBound
        text = literal
        installText(selection: sourceSelection, anchor: anchor, scrolling: true)
    }

    private func leadingWindow(with anchor: ViewportAnchor) -> Range<Int>? {
        guard let previous = previousScrollWindows.last, previous.lowerBound < origin, previous.contains(anchor.offset),
              let bottom = viewportAnchor(at: max(0, input.bounds.height - 2)),
              bottom.offset <= previous.upperBound else { return nil }
        return previous
    }

    private func trailingWindow(_ proposed: Range<Int>, with anchor: ViewportAnchor) -> Range<Int> {
        let lower = proposed.lowerBound
        guard lower > origin, mountedSourceRange.contains(lower),
              let line = base.line(at: lower), let authored = base.line(line), authored.lowerBound < lower,
              let position = input.position(from: input.beginningOfDocument, offset: lower - origin),
              let row = input.tokenizer.rangeEnclosingPosition(position, with: .line, inDirection: .storage(.forward)) else {
            return proposed
        }
        let start = origin + input.offset(from: input.beginningOfDocument, to: row.start)
        guard start > origin, start >= authored.lowerBound, start <= lower,
              Self.isWindowBoundary(start, in: base) else { return proposed }
        var end = start + min(Self.targetUnits, base.length - start)
        if !Self.isWindowBoundary(end, in: base) { end -= 1 }
        guard end > mountedSourceRange.upperBound, end >= anchor.offset else { return proposed }
        return start..<end
    }

    private var maximumViewportY: CGFloat {
        let inset = input.adjustedContentInset
        return max(-inset.top, input.contentSize.height + inset.bottom - input.bounds.height)
    }

    public func scrollViewWillBeginDragging(_ scrollView: UIScrollView) {
        if scrollView === input { clearViewportSeek() }
    }

    private func clearViewportSeek() {
        viewportSeek = nil
        keepsDocumentEndVisible = false
    }

    private func restoreViewport(_ anchor: ViewportAnchor, explicitSeek: Bool = false) {
        input.layoutIfNeeded()
        guard let position = input.position(from: input.beginningOfDocument, offset: anchor.offset - origin) else { return }
        let caret = input.caretRect(for: position)
        let y = caret.minY - anchor.displacement
        let top = -input.adjustedContentInset.top
        let bottom = maximumViewportY
        if explicitSeek {
            viewportSeek = anchor
            keepsDocumentEndVisible = mountedSourceRange.upperBound == base.length && y >= bottom && bottom > top
        }
        if keepsDocumentEndVisible, viewportSeek != nil, anchor.offset < base.length, caret.maxY <= bottom {
            keepsDocumentEndVisible = false
        }
        let offset = keepsDocumentEndVisible ? bottom : min(bottom, max(top, y))
        if abs(input.contentOffset.y - offset) > 0.5 {
            input.setContentOffset(CGPoint(x: input.contentOffset.x, y: offset), animated: false)
        }
    }

    private func restoreSeekIfNeeded() {
        guard !installing, !input.hasMarkedInput,
              viewportSeek != nil || keepsDocumentEndVisible else { return }
        installing = true
        defer { installing = false }
        if let viewportSeek {
            restoreViewport(viewportSeek)
            return
        }
        guard mountedSourceRange.upperBound == base.length else { return }
        input.layoutIfNeeded()
        let bottom = maximumViewportY
        guard abs(input.contentOffset.y - bottom) > 0.5 else { return }
        input.setContentOffset(CGPoint(x: input.contentOffset.x, y: bottom), animated: false)
    }
</host:copy>

Use the viewport's authored UTF-16 offsets to size and position the
document indicator. This gives a position even if a single physical line
spans many windows. Inset the indicator over the native text view without
changing the editor width. Dragging it or using its accessibility actions
loads the destination window, preserves selection and keeps the same first
responder. Scrubbing and accessibility actions refuse a seek during
composition so the provisional text stays in UIKit.
An authored line already has an exact UTF-16 start. Use that offset directly
for source navigation so rounding at a CRLF boundary cannot reveal the
preceding row. Both entry points preserve the independent source selection.
If the mounted window already covers the requested context, scroll it in place.
Replacing the text would discard TextKit's prepared layout and ask UIKit to
reinstall its active selection during a viewport-only operation.

<host:copy id="editor-swiftui-uikit-indicator">
    @discardableResult
    public func scroll(toDocumentFraction fraction: Double) -> Bool {
        guard fraction.isFinite else { return false }
        let bounded = min(1, max(0, fraction))
        var offset = bounded == 1 ? base.length : Int(Double(base.length) * bounded)
        if !Self.isWindowBoundary(offset, in: base) { offset -= 1 }
        return scroll(toSourceOffset: offset)
    }

    @discardableResult
    public func scroll(toLine line: Int) -> Bool {
        guard let range = base.line(line) else { return false }
        return scroll(toSourceOffset: range.lowerBound)
    }

    private func scroll(toSourceOffset offset: Int) -> Bool {
        guard !installing, !input.hasMarkedInput, input.bounds.height > 0,
              base.matches(snapshot), input.text?.utf8.elementsEqual(text.utf8) == true else { return false }
        let destination = NSRange(location: offset, length: 0)
        guard let window = Self.windowRange(around: destination, in: base) else { return false }
        let anchor = ViewportAnchor(offset: offset, displacement: 0)
        if origin <= window.lowerBound, mountedSourceRange.upperBound >= window.upperBound {
            installing = true
            defer { installing = false }
            restoreViewport(anchor, explicitSeek: true)
            container.setNeedsLayout()
            return true
        }
        guard let slice = base.string(in: window) else { return false }
        origin = window.lowerBound
        text = slice
        installText(selection: sourceSelection, anchor: anchor, explicitSeek: true)
        return true
    }

    private func refreshDocumentIndicator() {
        guard !installing, !input.hasMarkedInput else { return }
        let inset = input.adjustedContentInset
        let viewport = input.bounds.height - inset.top - inset.bottom
        let entireSourceIsMounted = origin == 0 && mountedUnits == base.length
        guard viewport > 0, base.length > 0,
              !entireSourceIsMounted || input.contentSize.height > viewport,
              let first = viewportAnchor(at: inset.top)?.offset,
              let last = viewportAnchor(at: input.bounds.height - inset.bottom - 1)?.offset else {
            indicator.isHidden = true
            return
        }
        let atEnd = origin + mountedUnits == base.length
            && input.bounds.maxY >= input.contentSize.height + inset.bottom - 1
        let visible = max(1, (atEnd ? base.length : last) - first)
        let length = Double(base.length)
        let position = atEnd ? 1 : min(1, Double(first) / max(1, length - Double(visible)))
        indicator.setProgress(position: position, visible: Double(visible) / length)
    }
</host:copy>

Keep provisional text in the native view until UIKit commits it. For ordinary
input, compare the unchanged spans and proposed replacement byte for byte. A
verified UIKit range avoids building arrays of graphemes for the entire window
and preserves the actual edit location within a run of repeated characters.
Composition and edits without a verified range use the grapheme comparison,
which also distinguishes canonically equivalent spellings. The Rust edit
rejects a stale revision. A rejected change restores the last committed text
and selection.

Keep the changed bytes and selections in a per-document history of up to
128 edits. The responder's undo manager routes Undo and Redo to this history
and disables TextKit's local registrations. Replay checks edit permission,
matches the bytes to replace and prepares the destination window before
applying the Rust edit. A refusal leaves the history entry available.
When the replacement and target fit in the mounted window, keep that
window and replace just the changed text in UIKit. This retains native
layout outside the edit. Recheck the window boundaries in the candidate
revision before making the change. A distant edit still installs a new
window.

Search can replace matches far from the UIKit window. Prepare that batch
against a temporary document that shares the rope, then admit the current
source in one commit. Validate the replacement window before applying the
live edit. Local history records the old text at each replaced range and
replays those ranges together. A live room submits the batch and its Undo
through the replica as single operations.

Completion batches carry the current top source anchor through the edits.
Store that choice with native history so Undo and Redo retain the viewport.
Keep the anchor through late TextKit and inline layout updates until the
next scroll gesture or editor input. The mounted window includes the resulting caret. When it cannot include
the old anchor, reveal the resulting selection.

<host:copy id="editor-swiftui-uikit-edits">
    fileprivate var editingAllowed: Bool {
        #if HICKORY_EDITOR_COLLABORATION
        guard roomAllowsEditing, !document.hasSavedPreview else { return false }
        #endif
        return permitsEdit?() ?? true
    }

    public func textView(_ textView: UITextView, shouldChangeTextIn range: NSRange, replacementText: String) -> Bool {
        proposedInputEdit = nil
        guard textView === input, !installing, selectionIsMounted, editingAllowed else { return false }
        if input.hasMarkedInput {
            return permitsMarkedInput(in: range, with: replacementText)
        }
        if range.location >= 0, range.location <= mountedUnits,
           range.length >= 0, range.length <= mountedUnits - range.location {
            let sourceRange = NSRange(location: origin + range.location, length: range.length)
            if !input.preparedTypedSourceInput, let replacement = prepareSourceInput?(sourceRange, replacementText) {
                if !replacement.isEmpty { _ = replaceMountedInput(range, with: replacement) }
                return false
            }
        }
        if handleOversizedInput(in: range, text: replacementText) { return false }
        proposedInputEdit = .init(range: range, replacement: replacementText)
        return true
    }

    fileprivate func consumeTypedSourceInput(_ text: String?) -> Bool {
        guard let handleTypedSourceInput, !installing, selectionIsMounted, editingAllowed, !input.hasMarkedInput,
              input.text?.utf8.elementsEqual(self.text.utf8) == true else { return false }
        let local = input.selectedRange
        guard local.location >= 0, local.location <= mountedUnits, local.length >= 0,
              local.length <= mountedUnits - local.location,
              NSRange(location: origin + local.location, length: local.length) == sourceSelection else { return false }
        if let text, let prepareSourceInput {
            // Completion can own a punctuation key. Consult it before pairing
            // and remember that this UIKeyInput call already offered the key.
            input.preparedTypedSourceInput = true
            if let replacement = prepareSourceInput(sourceSelection, text) {
                if !replacement.isEmpty { _ = replaceMountedInput(local, with: replacement) }
                return true
            }
        }
        return handleTypedSourceInput(text)
    }

    fileprivate func permitsMarkedInput(in range: NSRange, with replacement: String) -> Bool {
        let units = input.textStorage.length
        guard !installing, selectionIsMounted, editingAllowed, range.location >= 0, range.location <= units,
              range.length >= 0, range.length <= units - range.location else { return false }
        return replacement.utf16.count <= Self.maximumUnits - (units - range.length)
    }

    fileprivate func handleOversizedInput(in range: NSRange, text replacement: String) -> Bool {
        guard range.location >= 0, range.location <= mountedUnits,
              range.length >= 0, range.length <= mountedUnits - range.location else { return true }
        let units = replacement.utf16.count
        guard units > Self.maximumUnits - (mountedUnits - range.length) else { return false }
        _ = replaceMountedInput(range, with: replacement)
        return true
    }

    public func textPasteConfigurationSupporting(_ supporting: any UITextPasteConfigurationSupporting,
                                                 performPasteOf value: NSAttributedString, to range: UITextRange) -> UITextRange {
        guard supporting === input, input.window != nil, input.isEditable, !value.string.isEmpty else { return range }
        let start = input.offset(from: input.beginningOfDocument, to: range.start)
        let end = input.offset(from: input.beginningOfDocument, to: range.end)
        guard start >= 0, end >= start, end <= mountedUnits else { return range }
        let target = NSRange(location: start, length: end - start)
        if hasLargeSelection {
            guard target == projectedLargeSelection, replaceLargeSelection(with: value.string) else { return range }
        } else if !replaceMountedInput(target, with: value.string) { return range }
        return input.selectedTextRange ?? range
    }

    private func replaceMountedInput(_ range: NSRange, with replacement: String) -> Bool {
        guard !installing, selectionIsMounted, !input.hasMarkedInput, editingAllowed,
              input.text?.utf8.elementsEqual(text.utf8) == true else { return false }
        let start = origin + range.location
        let selection = NSRange(location: start + replacement.utf16.count, length: 0)
        if handleCommittedSourceInput?(NSRange(location: start, length: range.length), replacement, selection) == true {
            return true
        }
        return replaceSource(start..<(start + range.length), in: base, with: replacement,
                             selection: selection, keepingViewport: false)
    }

    public func textViewDidChange(_ textView: UITextView) {
        defer { proposedInputEdit = nil }
        commitInput()
    }

    public func textViewDidChangeSelection(_ textView: UITextView) {
        guard !installing, input.selectedTextRange != nil else { return }
        if let clipped = projectedLargeSelection, input.selectedRange == clipped { return }
        if !selectionIsMounted {
            guard input.text?.utf8.elementsEqual(text.utf8) == true else { return }
            selectionIsMounted = true
        }
        commitInput()
    }

    private func commitInput() {
        guard !installing, !input.hasMarkedInput else { return }
        let next = input.text ?? ""
        let units = next.utf16.count
        let local = input.selectedRange
        guard local.location >= 0, local.location <= units, local.length >= 0, local.length <= units - local.location else {
            installText(selection: sourceSelection)
            return
        }
        let selection = NSRange(location: origin + local.location, length: local.length)
        if text.utf8.elementsEqual(next.utf8) {
            if sourceSelection == selection { return }
            clearViewportSeek()
            sourceSelection = selection
            refreshInlineSelection()
            didSelect?(selection)
            #if HICKORY_EDITOR_COLLABORATION
            publishLocalCaret()
            #endif
            return
        }
        guard selectionIsMounted, units <= Self.maximumUnits, editingAllowed else {
            installText(selection: sourceSelection)
            return
        }

        let edit = inputEdit(to: next, selection: selection)
        let end = edit.start + edit.removed.utf16.count
        if handleCommittedSourceInput?(NSRange(location: edit.start, length: end - edit.start), edit.inserted, selection) == true {
            // A refused linked edit also consumes the event. In that case
            // the native text still shows the unadmitted single-field edit.
            if input.text?.utf8.elementsEqual(text.utf8) != true {
                installText(selection: sourceSelection)
            }
            return
        }
        guard let update = document.replace(edit.start..<end, in: base, with: edit.inserted) else {
            installText(selection: sourceSelection)
            return
        }
        recordLocalHistory(.single(edit))
        clearViewportSeek()
        previousScrollWindows.removeAll()
        base = snapshot
        text = next
        mountedUnits = units
        sourceSelection = selection
        requestCodeRuns()
        refreshStyles()
        container.setNeedsLayout()
        didEdit?(base, selection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty {
            roomDidProduceUpdate?(update)
            didProduceUpdate?(update)
        }
        publishLocalCaret()
        #endif
    }

    private func inputEdit(to next: String, selection: NSRange) -> SourceEdit {
        let proposed = proposedInputEdit ?? input.activeInsertion
        proposedInputEdit = nil
        let originalMark = input.originalMarkedRange
        if let range = originalMark ?? proposed?.range, let removed = Range(range, in: text) {
            let count = next.utf16.count - (text.utf16.count - range.length)
            if count >= 0, let inserted = Range(NSRange(location: range.location, length: count), in: next),
               originalMark != nil || proposed.map({ next[inserted].utf8.elementsEqual($0.replacement.utf8) }) == true,
               text[..<removed.lowerBound].utf8.elementsEqual(next[..<inserted.lowerBound].utf8),
               text[removed.upperBound...].utf8.elementsEqual(next[inserted.upperBound...].utf8) {
                return SourceEdit(start: origin + range.location, removed: String(text[removed]),
                                  inserted: String(next[inserted]), before: sourceSelection, after: selection)
            }
        }

        let old = Array(text)
        let new = Array(next)
        func equal(_ a: Character, _ b: Character) -> Bool { a.utf8.elementsEqual(b.utf8) }
        var head = 0
        var tail = 0
        let common = min(old.count, new.count)
        while head < common, equal(old[head], new[head]) { head += 1 }
        while tail < common - head, equal(old[old.count - 1 - tail], new[new.count - 1 - tail]) { tail += 1 }
        let start = origin + String(old[..<head]).utf16.count
        let removed = String(old[head..<(old.count - tail)])
        let replacement = String(new[head..<(new.count - tail)])
        return SourceEdit(start: start, removed: removed, inserted: replacement,
                          before: sourceSelection, after: selection)
    }

    private struct SourceEdit {
        let start: Int
        let removed: String
        let inserted: String
        let before: NSRange
        let after: NSRange
        var keepsViewport = false
    }

    private struct SourceBatch {
        let forward: [EditorReplacement]
        let inverse: [EditorReplacement]
        let before: NSRange
        let after: NSRange
        let keepsViewport: Bool
        let onReplay: ((Bool) -> Void)?
    }

    private enum HistoryEdit {
        case single(SourceEdit)
        case batch(SourceBatch)
    }

    private func recordLocalHistory(_ edit: HistoryEdit) {
        #if HICKORY_EDITOR_COLLABORATION
        guard document.replica == nil else { return }
        #endif
        undoEdits.append(edit)
        if undoEdits.count > 128 { undoEdits.removeFirst() }
        redoEdits.removeAll()
    }

    private func canReplay(redo: Bool) -> Bool {
        guard !installing, !input.hasMarkedInput, editingAllowed else { return false }
        #if HICKORY_EDITOR_COLLABORATION
        if let replica = document.replica { return replica.canReplayHistory(undo: !redo) }
        #endif
        return redo ? !redoEdits.isEmpty : !undoEdits.isEmpty
    }

    private func replay(redo: Bool) {
        guard canReplay(redo: redo) else { return }
        #if HICKORY_EDITOR_COLLABORATION
        if let replica = document.replica {
            var update: Data?
            let result = applyReplicaChange(replica) {
                guard let packet = replica.replayHistory(undo: !redo) else { return -1 }
                guard !packet.isEmpty else { return 0 }
                update = packet
                return 1
            }
            if result > 0, let update {
                didEdit?(base, sourceSelection)
                roomDidProduceUpdate?(update)
                didProduceUpdate?(update)
                publishLocalCaret()
            }
            return
        }
        #endif
        guard let entry = redo ? redoEdits.last : undoEdits.last else { return }
        let current = snapshot
        guard base.matches(current) else { return }
        if case .batch(let batch) = entry {
            let edits = redo ? batch.forward : batch.inverse
            let expected = redo ? batch.inverse : batch.forward
            guard zip(edits, expected).allSatisfy({ edit, prior in
                current.string(in: edit.range)?.utf8.elementsEqual(prior.text.utf8) == true
            }) else { return }
            if commitBatch(edits, selecting: redo ? batch.after : batch.before,
                           keepingViewport: batch.keepsViewport, record: { _ in
                self.moveHistory(entry, redo: redo)
            }) {
                batch.onReplay?(redo)
            }
            return
        }
        guard case .single(let edit) = entry else { return }
        let expected = redo ? edit.removed : edit.inserted
        let replacement = redo ? edit.inserted : edit.removed
        let selection = redo ? edit.after : edit.before
        let range = edit.start..<(edit.start + expected.utf16.count)
        guard current.string(in: range)?.utf8.elementsEqual(expected.utf8) == true,
              let window = replacementWindow(range, with: replacement, selection: selection,
                                             keepingViewport: edit.keepsViewport, retainingMountedWindow: true),
              document.replace(range, in: current, with: replacement) != nil else { return }
        let mountedEdit: (range: NSRange, text: String)?
        if window.start == origin, range.lowerBound >= origin, range.upperBound <= origin + mountedUnits,
           window.text.utf16.count == mountedUnits - range.count + replacement.utf16.count,
           input.text?.utf8.elementsEqual(text.utf8) == true {
            mountedEdit = (NSRange(location: range.lowerBound - origin, length: range.count), replacement)
        } else {
            mountedEdit = nil
        }
        moveHistory(entry, redo: redo)
        base = snapshot
        origin = window.start
        text = window.text
        installText(selection: selection, anchor: window.anchor, replacingMounted: mountedEdit)
        if window.anchor == nil, selection.length <= Self.maximumUnits { revealInputSelection(selection) }
        didEdit?(base, selection)
    }

    private func moveHistory(_ entry: HistoryEdit, redo: Bool) {
        if redo {
            redoEdits.removeLast()
            undoEdits.append(entry)
        } else {
            undoEdits.removeLast()
            redoEdits.append(entry)
        }
    }
</host:copy>

Attach one Yrs replica to a surface in a collaboration build. Send the
opaque local update through the host's transport and feed received updates
back on the main actor. Peer changes and local Yrs Undo use the same
relative positions to resolve the visible row and selection after edits.
A peer update that changes the document dismisses an active candidate
before installing the new source window. A duplicate update leaves the
current text view alone. Local Undo emits a new update and leaves peer
transactions in the document.

<host:copy id="editor-swiftui-uikit-replicas">
    #if HICKORY_EDITOR_COLLABORATION
    @discardableResult
    public func applyRemote(_ update: Data) -> Bool {
        guard let replica = document.replica, !installing else { return false }
        if document.hasSavedPreview { return replica.merge(update) >= 0 }
        let result = applyReplicaChange(replica) { replica.merge(update) }
        if result >= 0 { container.setNeedsLayout() }
        if result > 0 {
            didApplyRemote?(base, sourceSelection)
            publishLocalCaret()
        }
        return result >= 0
    }

    private func applyReplicaChange(_ replica: RustEditorReplica, mutate: () -> Int32) -> Int32 {
        let previousSelection = sourceSelection
        let start = replica.relativePosition(in: base, offset: previousSelection.location)
        let end = previousSelection.length == 0 ? start
            : replica.relativePosition(in: base, offset: NSMaxRange(previousSelection), rightAffinity: false)
        let viewport = input.hasMarkedInput ? nil : viewportAnchor()
        let viewportPosition = viewport.flatMap { replica.relativePosition(in: base, offset: $0.offset) }
        let result = mutate()
        guard result > 0 else { return result }

        let current = snapshot
        func boundary(_ offset: Int) -> Int {
            let bounded = min(current.length, max(0, offset))
            return Self.isWindowBoundary(bounded, in: current) ? bounded : bounded - 1
        }
        let first = boundary(start.flatMap(replica.resolve) ?? previousSelection.location)
        let last = max(first, boundary(end.flatMap(replica.resolve) ?? NSMaxRange(previousSelection)))
        let selection = NSRange(location: first, length: last - first)
        let offset = boundary(viewportPosition.flatMap(replica.resolve) ?? viewport?.offset ?? first)
        base = current
        if let window = Self.window(around: NSRange(location: offset, length: 0), in: current) {
            origin = window.start
            text = window.text
            installText(selection: selection, anchor: ViewportAnchor(offset: offset, displacement: viewport?.displacement ?? 0))
        } else {
            origin = 0
            text = current.prefix(of: 0..<current.length, limit: Self.targetUnits)
            installText(selection: selection)
        }
        return result
    }
    #endif
</host:copy>

Use the same relative position bytes for local and remote carets. A host
publishes the local caret after the document update so the receiver can
resolve it. Keep received anchors even when they are offscreen or depend on
updates that have yet to arrive. Only visible carets get geometry and the
overlay clears during marked input, when UIKit's offsets include the
provisional text.

<host:copy id="editor-swiftui-uikit-presence">
    #if HICKORY_EDITOR_COLLABORATION
    public var localCaretPosition: Data? {
        guard !input.hasMarkedInput, let replica = document.replica else { return nil }
        return replica.relativePosition(in: base, offset: NSMaxRange(sourceSelection))
    }

    public func setPeerCaret(clientID: UInt32, relativePosition: Data?) {
        guard let replica = document.replica, replica.clientID != clientID else { return }
        if let relativePosition, !(1...64).contains(relativePosition.count) { return }
        guard peerCarets[clientID] != relativePosition else { return }
        peerCarets[clientID] = relativePosition
        container.setNeedsLayout()
    }

    public func peerCaretOffset(clientID: UInt32) -> Int? {
        guard let replica = document.replica, let position = peerCarets[clientID] else { return nil }
        return replica.resolve(position)
    }

    func peerCaretFrame(clientID: UInt32) -> CGRect? { container.peerOverlay.frames[clientID] }

    private func publishLocalCaret() {
        guard didChangeCaret != nil || roomSelectionChanged != nil,
              let position = localCaretPosition, publishedCaret != position else { return }
        publishedCaret = position
        roomSelectionChanged?()
        didChangeCaret?(position)
    }

    private func refreshPeerCarets() {
        let overlay = container.peerOverlay
        var frames: [UInt32: CGRect] = [:]
        if !installing, !input.hasMarkedInput {
            let viewport = overlay.bounds.inset(by: input.adjustedContentInset)
            for (client, anchor) in peerCarets {
                guard let offset = document.replica?.resolve(anchor), offset >= origin, offset <= origin + mountedUnits,
                      let position = input.position(from: input.beginningOfDocument, offset: offset - origin) else { continue }
                let caret = input.caretRect(for: position)
                guard !caret.isNull, !caret.isInfinite, caret.height > 0 else { continue }
                let rect = input.convert(CGRect(x: caret.minX, y: caret.minY, width: 2, height: caret.height), to: overlay)
                let visible = rect.intersection(viewport)
                if !visible.isEmpty { frames[client] = visible }
            }
        }
        overlay.frames = frames
    }
    #endif
}
</host:copy>

The native responder uses the surface's source history. UIKit keeps the
input session and reports marked text while the source guards decide when
a candidate becomes an edit. Retain the original input range through updates
and use it when the unchanged prefix and suffix agree. This places a commit
correctly even inside repeated text. Check the window limit before sending a
candidate to UIKit, including when the input method updates an existing mark.
When Select All exceeds the window budget,
retain the authored selection in the surface and project its visible part
into UIKit. Read the full range from the current snapshot for Copy or Cut.
Route replacements through the same revision and permission checks as widget
edits. Undo can restore the selection without mounting its full text.
When UIKit supplies a committed paste or insertion that exceeds the window,
apply its authored range before loading the bounded slice around the new
caret. Keep provisional input in UIKit so composition still owns its marks.

An attached language popup can temporarily publish Tab and Return bindings.
Send their input back through the normal source edit bridge. When no popup
owns the keys, preserve the existing field traversal and native editing.

<host:copy id="editor-swiftui-uikit-responder">
private final class RustEditorUndoManager: UndoManager {
    var canReplay: ((Bool) -> Bool)?
    var replay: ((Bool) -> Void)?

    override var canUndo: Bool { canReplay?(false) == true }
    override var canRedo: Bool { canReplay?(true) == true }
    override func undo() { replay?(false) }
    override func redo() { replay?(true) }
}

@MainActor private final class RustInlineLayout: NSObject, @preconcurrency NSLayoutManagerDelegate {
    private(set) var slots: [NSRange: CGSize] = [:]
    private(set) var codeRuns: [Range<Int>] = []
    var admitsCodeRuns: (() -> Bool)?

    func updateCodeRuns(_ next: [Range<Int>], in manager: NSLayoutManager) {
        guard next != codeRuns else { return }
        codeRuns = next
        manager.delegate = self
        let units = manager.textStorage?.length ?? 0
        if units > 0 {
            manager.invalidateLayout(forCharacterRange: NSRange(location: 0, length: units), actualCharacterRange: nil)
        }
    }

    private func allowsCodeBreak(at index: Int) -> Bool {
        guard !codeRuns.isEmpty, admitsCodeRuns?() == true else { return true }
        var low = 0, high = codeRuns.count
        while low < high {
            let middle = (low + high) / 2
            if codeRuns[middle].upperBound <= index { low = middle + 1 }
            else { high = middle }
        }
        return low == codeRuns.count || index <= codeRuns[low].lowerBound
    }

    func update(_ next: [NSRange: CGSize], in manager: NSLayoutManager) {
        guard next != slots else { return }
        let changed = Set(slots.keys).union(next.keys).filter { slots[$0] != next[$0] }
        slots = next
        manager.delegate = self
        for range in changed {
            manager.invalidateGlyphs(forCharacterRange: range, changeInLength: 0, actualCharacterRange: nil)
        }
    }

    func layoutManager(_ manager: NSLayoutManager, shouldGenerateGlyphs glyphs: UnsafePointer<CGGlyph>,
                       properties: UnsafePointer<NSLayoutManager.GlyphProperty>, characterIndexes: UnsafePointer<Int>,
                       font: UIFont, forGlyphRange range: NSRange) -> Int {
        guard !slots.isEmpty else { return 0 }
        var projected = Array(UnsafeBufferPointer(start: properties, count: range.length))
        for index in projected.indices {
            let offset = characterIndexes[index]
            guard let slot = slots.keys.first(where: { NSLocationInRange(offset, $0) }) else { continue }
            projected[index] = offset == slot.location ? .controlCharacter : .null
        }
        projected.withUnsafeBufferPointer {
            manager.setGlyphs(glyphs, properties: $0.baseAddress!, characterIndexes: characterIndexes,
                              font: font, forGlyphRange: range)
        }
        return range.length
    }

    func layoutManager(_ manager: NSLayoutManager, shouldUse action: NSLayoutManager.ControlCharacterAction,
                       forControlCharacterAt index: Int) -> NSLayoutManager.ControlCharacterAction {
        slots.keys.contains { $0.location == index } ? .whitespace : action
    }

    func layoutManager(_ manager: NSLayoutManager, boundingBoxForControlGlyphAt glyphIndex: Int,
                       for textContainer: NSTextContainer, proposedLineFragment rect: CGRect,
                       glyphPosition: CGPoint, characterIndex: Int) -> CGRect {
        let size = slots.first { $0.key.location == characterIndex }?.value ?? .zero
        return CGRect(origin: .zero, size: size)
    }

    func layoutManager(_ manager: NSLayoutManager, shouldBreakLineByWordBeforeCharacterAt index: Int) -> Bool {
        allowsCodeBreak(at: index) && !slots.keys.contains { index > $0.location && NSLocationInRange(index, $0) }
    }

    func layoutManager(_ manager: NSLayoutManager, shouldBreakLineByHyphenatingBeforeCharacterAt index: Int) -> Bool {
        allowsCodeBreak(at: index)
    }

    func layoutManager(_ manager: NSLayoutManager, shouldSetLineFragmentRect rect: UnsafeMutablePointer<CGRect>,
                       lineFragmentUsedRect used: UnsafeMutablePointer<CGRect>, baselineOffset: UnsafeMutablePointer<CGFloat>,
                       in textContainer: NSTextContainer, forGlyphRange glyphs: NSRange) -> Bool {
        let characters = manager.characterRange(forGlyphRange: glyphs, actualGlyphRange: nil)
        let height = slots.filter { NSLocationInRange($0.key.location, characters) }.map(\.value.height).max() ?? 0
        let extra = height - rect.pointee.height
        guard extra > 0 else { return false }
        rect.pointee.size.height += extra
        used.pointee.size.height += extra
        baselineOffset.pointee += extra / 2
        return true
    }
}

private final class RustEditorTextView: UITextView {
    struct InputEdit {
        let range: NSRange
        let replacement: String
    }

    private var settingMark = false
    weak var surface: RustEditorSurface?
    private(set) var activeInsertion: InputEdit?
    var preparedTypedSourceInput = false
    private(set) var originalMarkedRange: NSRange?
    fileprivate let history: RustEditorUndoManager = {
        let manager = RustEditorUndoManager()
        manager.disableUndoRegistration()
        return manager
    }()
    override var undoManager: UndoManager? { history }
    var hasMarkedInput: Bool { settingMark || markedTextRange != nil }
    var didUnmark: (() -> Void)?
    var revealInputSelection: (() -> Bool)?
    #if HICKORY_EDITOR_COLLABORATION
    var didChangeMarkedInput: (() -> Void)?
    #endif

    override func canPerformAction(_ action: Selector, withSender sender: Any?) -> Bool {
        if let surface, !hasMarkedInput {
            if action == #selector(selectAll(_:)), surface.usesSourceSelectAll { return !surface.hasLargeSelection }
            if surface.hasLargeSelection {
                if action == #selector(copy(_:)) { return true }
                if action == #selector(cut(_:)) { return surface.editingAllowed }
                if action == #selector(paste(_:)) { return surface.editingAllowed && surface.pasteboard.hasStrings }
            }
        }
        return super.canPerformAction(action, withSender: sender)
    }

    override func selectAll(_ sender: Any?) {
        guard let surface, surface.usesSourceSelectAll else { super.selectAll(sender); return }
        surface.selectDocument()
    }

    override func copy(_ sender: Any?) {
        guard let surface, surface.hasLargeSelection else { super.copy(sender); return }
        surface.copyLargeSelection()
    }

    override func cut(_ sender: Any?) {
        guard let surface, surface.hasLargeSelection else { super.cut(sender); return }
        surface.copyLargeSelection(cutting: true)
    }

    override func paste(_ sender: Any?) {
        guard let surface, surface.hasLargeSelection else { super.paste(sender); return }
        guard surface.editingAllowed, let replacement = surface.pasteboard.string, !replacement.isEmpty else { return }
        surface.replaceLargeSelection(with: replacement)
    }

    override var keyCommands: [UIKeyCommand]? {
        guard !hasMarkedInput else { return super.keyCommands }
        if surface?.completionKeyAvailable?() == true {
            var commands = ["\t", "\r"].map { input in
                let command = UIKeyCommand(input: input, modifierFlags: [], action: #selector(insertCompletionKey(_:)))
                command.discoverabilityTitle = "Accept completion"
                command.wantsPriorityOverSystemBehavior = true
                return command
            }
            if surface?.handleCompletionControl != nil {
                for (input, title) in [(UIKeyCommand.inputUpArrow, "Previous completion"),
                                       (UIKeyCommand.inputDownArrow, "Next completion"),
                                       (UIKeyCommand.inputEscape, "Dismiss completions")] {
                    let command = UIKeyCommand(input: input, modifierFlags: [], action: #selector(controlCompletion(_:)))
                    command.discoverabilityTitle = title
                    command.wantsPriorityOverSystemBehavior = true
                    commands.append(command)
                }
            }
            return commands + (super.keyCommands ?? [])
        }
        guard surface?.fieldCommandsAvailable?() == true else { return super.keyCommands }
        let commands = [
            UIKeyCommand(input: "\t", modifierFlags: [], action: #selector(nextField)),
            UIKeyCommand(input: "\t", modifierFlags: .shift, action: #selector(previousField)),
            UIKeyCommand(input: UIKeyCommand.inputEscape, modifierFlags: [], action: #selector(finishFields)),
        ]
        for command in commands { command.wantsPriorityOverSystemBehavior = true }
        return commands + (super.keyCommands ?? [])
    }

    @objc private func insertCompletionKey(_ command: UIKeyCommand) {
        guard !hasMarkedInput else { return }
        let text = command.input == "\r" ? "\n" : "\t"
        if surface?.handleCompletionKey?(text) != true { insertText(text) }
    }

    @objc private func controlCompletion(_ command: UIKeyCommand) {
        guard !hasMarkedInput, let input = command.input else { return }
        surface?.handleCompletionControl?(input)
    }

    @objc private func nextField() { if surface?.handleFieldCommand?(.next) != true { insertText("\t") } }
    @objc private func previousField() { _ = surface?.handleFieldCommand?(.previous) }
    @objc private func finishFields() { _ = surface?.handleFieldCommand?(.finish) }

    override func insertText(_ text: String) {
        if let surface, surface.hasLargeSelection { surface.replaceLargeSelection(with: text); return }
        guard revealInputSelection?() ?? false else { return }
        if hasMarkedInput {
            guard permitsMarkedUpdate(text) else { return }
            updateMarkedInput { super.insertText(text) }
            return
        }
        if text == "\t", surface?.handleFieldCommand?(.next) == true { return }
        if surface?.handleOversizedInput(in: selectedRange, text: text) == true { return }
        defer { preparedTypedSourceInput = false }
        if surface?.consumeTypedSourceInput(text) == true { return }
        // UIKeyInput can edit without calling the delegate's should-change method.
        activeInsertion = InputEdit(range: selectedRange, replacement: text)
        defer { activeInsertion = nil }
        super.insertText(text)
    }

    override func deleteBackward() {
        if let surface, surface.hasLargeSelection { surface.replaceLargeSelection(with: ""); return }
        guard revealInputSelection?() ?? false else { return }
        if hasMarkedInput { updateMarkedInput { super.deleteBackward() }; return }
        if surface?.consumeTypedSourceInput(nil) == true { return }
        // When UIKit bypasses should-change, retain the actual deletion
        // target. A diff alone can choose the wrong end of a repeated word.
        let selected = selectedRange
        let units = (text ?? "") as NSString
        if selected.length > 0, NSMaxRange(selected) <= units.length {
            activeInsertion = InputEdit(range: selected, replacement: "")
        } else if selected.location > 0, selected.location <= units.length {
            activeInsertion = InputEdit(range: units.rangeOfComposedCharacterSequence(at: selected.location - 1), replacement: "")
        }
        defer { activeInsertion = nil }
        super.deleteBackward()
    }

    override func setMarkedText(_ markedText: String?, selectedRange: NSRange) {
        guard revealInputSelection?() ?? false, permitsMarkedUpdate(markedText ?? "") else { return }
        if !hasMarkedInput { originalMarkedRange = self.selectedRange }
        updateMarkedInput { super.setMarkedText(markedText, selectedRange: selectedRange) }
    }

    override func unmarkText() {
        updateMarkedInput { super.unmarkText() }
    }

    private func permitsMarkedUpdate(_ replacement: String) -> Bool {
        let range = markedTextRange.map { range in
            let start = offset(from: beginningOfDocument, to: range.start)
            return NSRange(location: start, length: offset(from: range.start, to: range.end))
        } ?? selectedRange
        return surface?.permitsMarkedInput(in: range, with: replacement) == true
    }

    private func updateMarkedInput(_ update: () -> Void) {
        let alreadyUpdating = settingMark
        settingMark = true
        update()
        settingMark = alreadyUpdating
        if alreadyUpdating { return }
        if markedTextRange == nil {
            didUnmark?()
            originalMarkedRange = nil
        }
        #if HICKORY_EDITOR_COLLABORATION
        didChangeMarkedInput?()
        #endif
    }
}
</host:copy>

Mount the text view at the container's full bounds. The overlay only receives
touches around the thumb so the rest of the trailing edge remains editable.
Map the thumb's travel to the scrollable portion of the source and expose
the same operation as an adjustable accessibility element.

<host:copy id="editor-swiftui-uikit-indicator-view">
private final class RustEditorContainer: UIView {
    private let editor: UITextView
    private let indicator: RustEditorScrollIndicator
    #if HICKORY_EDITOR_COLLABORATION
    let peerOverlay = RustEditorPeerOverlay()
    #endif
    var resizeEditor: ((CGRect) -> Void)?
    var didLayout: (() -> Void)?

    init(editor: UITextView, indicator: RustEditorScrollIndicator) {
        self.editor = editor
        self.indicator = indicator
        super.init(frame: .zero)
        addSubview(editor)
        #if HICKORY_EDITOR_COLLABORATION
        addSubview(peerOverlay)
        #endif
        addSubview(indicator)
    }

    required init?(coder: NSCoder) { nil }

    override func layoutSubviews() {
        super.layoutSubviews()
        if editor.frame != bounds {
            if let resizeEditor { resizeEditor(bounds) }
            else { editor.frame = bounds }
        }
        #if HICKORY_EDITOR_COLLABORATION
        if peerOverlay.frame != bounds { peerOverlay.frame = bounds }
        #endif
        let track = CGRect(x: bounds.maxX - 22, y: bounds.minY, width: 22, height: bounds.height)
        if indicator.frame != track { indicator.frame = track }
        didLayout?()
    }
}

private final class RustEditorScrollIndicator: UIView {
    private let thumb = UIView()
    private var position = 0.0
    private var visible = 1.0
    private var grab: CGFloat = 0
    var seek: ((Double) -> Void)?

    init() {
        super.init(frame: .zero)
        thumb.backgroundColor = UIColor.secondaryLabel
        thumb.layer.cornerRadius = 1.5
        thumb.isUserInteractionEnabled = false
        addSubview(thumb)
        addGestureRecognizer(UIPanGestureRecognizer(target: self, action: #selector(drag(_:))))
        isAccessibilityElement = true
        accessibilityLabel = "Document position"
        accessibilityIdentifier = "hickory.documentPosition"
        accessibilityTraits = .adjustable
        isHidden = true
    }

    required init?(coder: NSCoder) { nil }

    func setProgress(position: Double, visible: Double) {
        self.position = position
        self.visible = visible
        isHidden = false
        accessibilityValue = position.formatted(.percent.precision(.fractionLength(0)))
        setNeedsLayout()
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        let track = max(0, bounds.height - 8)
        let height = min(track, max(20, track * visible))
        thumb.frame = CGRect(x: bounds.maxX - 6, y: 4 + (track - height) * position, width: 3, height: height)
    }

    override func point(inside point: CGPoint, with event: UIEvent?) -> Bool {
        super.point(inside: point, with: event)
            && abs(point.y - thumb.frame.midY) <= max(22, thumb.frame.height / 2)
    }

    @objc private func drag(_ recognizer: UIPanGestureRecognizer) {
        let y = recognizer.location(in: self).y
        if recognizer.state == .began { grab = y - thumb.frame.minY }
        guard recognizer.state == .changed || recognizer.state == .ended else { return }
        let travel = bounds.height - 8 - thumb.frame.height
        if travel > 0 { move(to: Double((y - 4 - grab) / travel)) }
    }

    private func move(to position: Double) {
        let bounded = min(1, max(0, position))
        seek?(bounded == 1 ? 1 : bounded * max(0, 1 - visible))
    }

    override func accessibilityIncrement() { move(to: position + 0.1) }
    override func accessibilityDecrement() { move(to: position - 0.1) }
}
</host:copy>

Draw only the clipped caret rectangles. The overlay leaves taps, scrolling
and the accessibility tree with the native input and the scroll indicator.

<host:copy id="editor-swiftui-uikit-peer-overlay">
#if HICKORY_EDITOR_COLLABORATION
private final class RustEditorPeerOverlay: UIView {
    var frames: [UInt32: CGRect] = [:] {
        didSet { if frames != oldValue { setNeedsDisplay() } }
    }

    init() {
        super.init(frame: .zero)
        isOpaque = false
        isUserInteractionEnabled = false
        accessibilityElementsHidden = true
    }

    required init?(coder: NSCoder) { nil }

    override func draw(_ rect: CGRect) {
        for (client, frame) in frames {
            UIColor(hue: CGFloat(client % 360) / 360, saturation: 0.85, brightness: 0.8, alpha: 1).setFill()
            UIRectFill(frame)
        }
    }
}
#endif
#endif
</host:copy>

### Check edits on a mounted iOS text view

The simulator fixture opens 120,000 CRLF lines, seeks to line 100,001, and
checks that UIKit receives at most 8,192 UTF-16 units during either seek.
Drive native insertion, undo, redo and marked input. Read the Rust snapshot
before unmarking to verify that a candidate stays local. Make a second edit
in the opening window, replay both edits through the same responder's undo
manager and check the full source and selection on each step. Verify that
read-only input leaves history available when editing is restored.
Drive the scroll view to both window edges and check that the shared row
stays in place, source bytes stay fixed and the offscreen caret remains the
target of the next keystroke. Then use the mounted indicator to move by a
document fraction and verify the beginning and end of the track.
Launch with `--wrap-resize` to seek into one oversized authored line and
change the mounted view width in both directions. Check the same source
row's screen position, the offscreen selection and the bounded native text.
Use `--wrap-window` to scroll forward and backward through a single oversized
line at a fixed width and compare the caret columns and row heights.
Use `--code-wrap` to compare the native caret heights at both ends of a
quoted argument before and after publishing code metadata. A width where the
default wrap splits the phrase should put it on one row in code. Use
`--code-context` to check lexical context across the mounted window boundary,
including an offscreen edit to a multiline comment opener.
Use `--code-long-line` to seek across a single oversized authored line.
The protected part of a literal stays recognized when its opener is offscreen,
and the native delegate allows a break at the next argument.

Measure the mounted UIKit surface with the same four inputs as AppKit. Seek
and type through native caret geometry, then use the editor's whole-document
scroll path to move between distant source windows without moving selection.
Time UIKit layout after each operation. Print the individual samples and
the process high-water RSS after each workload. Build and hash the input
outside the clocks. Require exact source recovery after the final scroll.
Use `--measure-stock` to run the same operation sequence on a stock
UITextView with its normal full-document TextKit storage. Each backend
accepts `--workload` followed by `blazor`, `blazor128`, `crlf` or
`unicode`. Isolate one workload per launch to attribute process peak
memory and identify where a long run stops. The stock scroll uses a
fraction of its native vertical scroll extent. The Rust scroll uses a
source fraction to navigate across bounded windows.
Write each accepted timing sample after stopping its clock. Mark seeks,
inserts, backspaces, resizes and scrolls separately so a stalled run retains
its last operation. Sample the process high-water RSS on a background timer
so a blocked main thread can still leave a memory receipt. Those receipts
describe progress before the stop. The final verdict follows byte recovery.

Use `--verify-stock` to mount a stock UITextView above the Rust-backed
editor. Give both the same source, font and viewport width. Compare snapshots
of the displayed text and UTF-16 selection after identical native inputs,
then check the Rust snapshot through the marked-text preview and commit.
Compare caret and hit geometry at the same position after a vertical pan.
The public UIKit replay methods exercise the controls from inside the
fixture. System keyboard and external accessibility need separate runs.

The interactive launch flags mount one editor at a time in the same frame.
After the fixture is installed, put its native scroll view at the top so
both launches begin with the same position for the first row. Leave input
to the external test driver. The receipt button reads
selection, scroll position and a hash of the authored source after a gesture.
Use it to check the result without calling the editor's selection or scroll
APIs from the witness.

<host:copy id="editor-swiftui-uikit-witness">
import CryptoKit
import Foundation
import SwiftUI
import UIKit

@main
struct EditorWitness: App {
    @State private var host = RustEditorSurface(text: String(repeating: "café 😀 original\r\n", count: 120_000))!
    @State private var stock = UITextView()
    @State private var interactionReceipt = ""
    #if HICKORY_EDITOR_COLLABORATION
    @State private var left = RustEditorSurface(replica: RustEditorReplica(clientID: 1))!
    @State private var right = RustEditorSurface(replica: RustEditorReplica(clientID: 2))!
    @State private var preview = RustEditorSurface(text: "one 😀\r\nsecond line\r\n")!
    #endif

    var body: some Scene {
        WindowGroup {
            editors.task {
                try? await Task.sleep(for: .milliseconds(300))
                if CommandLine.arguments.contains("--interactive-stock") ||
                    CommandLine.arguments.contains("--interactive-editor") {
                    prepareInteraction()
                    return
                }
                let result = await runWitness()
                let report = URL.documentsDirectory.appending(path: "result.txt")
                try? result.write(to: report, atomically: true, encoding: .utf8)
                print(result)
            }
        }
    }

    @ViewBuilder private var editors: some View {
        if CommandLine.arguments.contains("--interactive-stock") ||
            CommandLine.arguments.contains("--interactive-editor") {
            VStack(spacing: 0) {
                if interactiveInput === stock { StockEditor(view: stock) }
                else { RustEditor(surface: host) }
                Button("Read editor state", action: recordInteraction)
                    .disabled(interactionReceipt.isEmpty)
                Text(interactionReceipt).lineLimit(1).accessibilityIdentifier("editor-receipt")
            }
        } else if CommandLine.arguments.contains("--verify-stock") {
            VStack(spacing: 0) {
                StockEditor(view: stock)
                Divider()
                RustEditor(surface: host)
            }
        } else if CommandLine.arguments.contains("--measure-stock") {
            StockEditor(view: stock)
        } else {
            regularEditors
        }
    }

    private struct StockEditor: UIViewRepresentable {
        let view: UITextView
        func makeUIView(context: Context) -> UITextView { view }
        func updateUIView(_ view: UITextView, context: Context) {}
    }

    private var interactiveInput: UITextView {
        CommandLine.arguments.contains("--interactive-stock") ? stock : host.editor
    }

    @MainActor private func prepareInteraction() {
        let source = "café 🐝 first\r\n" + (1...85).map { "Row \($0) retains source and viewport.\r\n" }.joined()
        let input = interactiveInput
        if input === stock {
            stock.font = host.editor.font
            stock.textContainerInset = host.editor.textContainerInset
            stock.textContainer.lineFragmentPadding = host.editor.textContainer.lineFragmentPadding
            stock.autocorrectionType = .no
            stock.text = source
            stock.selectedRange = NSRange(location: 0, length: 0)
        } else {
            guard host.synchronize(source: source, selection: NSRange(location: 0, length: 0)) else { return }
        }
        input.layoutIfNeeded()
        input.setContentOffset(CGPoint(x: -input.adjustedContentInset.left,
                                      y: -input.adjustedContentInset.top), animated: false)
        input.accessibilityIdentifier = "interactive-source"
        recordInteraction()
    }

    @MainActor private func recordInteraction() {
        let input = interactiveInput
        let selection = input === stock ? stock.selectedRange : host.sourceSelection
        let source = input === stock ? stock.text : host.snapshot.string(in: 0..<host.snapshot.length)
        guard let source else { return }
        let digest = SHA256.hash(data: Data(source.utf8)).map { String(format: "%02x", $0) }.joined()
        interactionReceipt = "\(selection.location) \(selection.length) \(Int(input.contentOffset.y.rounded())) \(digest)"
    }

    @ViewBuilder private var regularEditors: some View {
        #if HICKORY_EDITOR_COLLABORATION
        if roomEndpoint != nil || CommandLine.arguments.contains("--replicas") {
            HStack(spacing: 1) {
                RustEditor(surface: roomEndpoint == nil ? left : preview)
                RustEditor(surface: right)
            }
        } else {
            RustEditor(surface: host)
        }
        #else
        RustEditor(surface: host)
        #endif
    }

    @MainActor private func runWitness() async -> String {
        if CommandLine.arguments.contains("--verify-stock") { return await verifyStock() }
        #if HICKORY_EDITOR_COLLABORATION
        if CommandLine.arguments.contains("--room") {
            guard let endpoint = roomEndpoint else { return "FAIL supply a WebSocket room URL" }
            let proxy = roomURL(after: "--room-fault-proxy")
            if CommandLine.arguments.contains("--room-fault-proxy"), proxy == nil {
                return "FAIL supply a WebSocket fault proxy URL"
            }
            return await verifyRoom(endpoint, faultProxy: proxy)
        }
        if CommandLine.arguments.contains("--replicas") { return verifyReplicas() }
        #endif
        if CommandLine.arguments.contains("--wrap-resize") { return verifyWrapResize() }
        if CommandLine.arguments.contains("--wrap-window") { return verifyWrapWindow() }
        if CommandLine.arguments.contains("--code-wrap") { return await verifyCodeWrap() }
        if CommandLine.arguments.contains("--code-context") { return await verifyCodeContext() }
        if CommandLine.arguments.contains("--code-long-line") { return await verifyCodeLongLine() }
        if CommandLine.arguments.contains("--measure-editor") { return measureEditor() }
        if CommandLine.arguments.contains("--measure-stock") { return measureEditor(useStock: true) }
        return verify()
    }

    @MainActor private func verifyStock() async -> String {
        struct State: Encodable {
            let event: String
            let text: String
            let selection: NSRange
            let marked: Bool
        }
        let first = "café 🐝 first\r\n"
        let source = first + (1...42).map { "Row \($0) retains source and viewport.\r\n" }.joined()
        let range = (source as NSString).range(of: "🐝")
        let editor = host.editor
        stock.font = editor.font
        stock.autocorrectionType = .no
        stock.smartQuotesType = .no
        stock.smartDashesType = .no
        stock.textContainerInset = editor.textContainerInset
        stock.textContainer.lineFragmentPadding = editor.textContainer.lineFragmentPadding
        stock.text = source
        guard let window = editor.window, stock.window === window, host.synchronize(source: source, selection: range) else {
            return "FAIL stock and Rust must mount in the same window"
        }
        let board = UIPasteboard.general
        let oldItems = board.items
        defer { board.items = oldItems }
        var trace: [String: [State]] = [:]
        var geometry: [String: [CGFloat]] = [:]
        for (name, view) in [("stock", stock), ("rust", editor)] {
            guard view.becomeFirstResponder(), let history = view.undoManager else { return "FAIL \(name) responder" }
            func record(_ event: String) {
                trace[name, default: []].append(State(event: event, text: view.text, selection: view.selectedRange,
                                                       marked: view.markedTextRange != nil))
            }
            view.selectedRange = range
            record("select emoji")
            board.string = nil
            view.copy(nil)
            guard board.string == "🐝" else { return "FAIL \(name) clipboard copy" }
            history.beginUndoGrouping()
            view.insertText("λ")
            history.endUndoGrouping()
            record("replace")
            guard history.canUndo else { return "FAIL \(name) native undo registration" }
            history.undo()
            record("undo")
            guard history.canRedo else { return "FAIL \(name) native redo registration" }
            history.redo()
            record("redo")
            let beforeMark = host.snapshot
            view.setMarkedText("候補", selectedRange: NSRange(location: 2, length: 0))
            record("marked")
            guard view.markedTextRange != nil, name != "rust" || host.snapshot.matches(beforeMark) else {
                return "FAIL \(name) provisional composition"
            }
            view.unmarkText()
            record("commit")
            let beforePaste = view.text!
            board.string = "🐝"
            view.paste(nil)
            for _ in 0..<80 {
                if view.text != beforePaste { break }
                try? await Task.sleep(for: .milliseconds(25))
            }
            record("paste")
            guard view.text != beforePaste,
                  name != "rust" || host.snapshot.matchesText(view.text) else { return "FAIL \(name) clipboard paste" }
            window.layoutIfNeeded()
            view.layoutIfNeeded()
            guard let selected = view.selectedTextRange else { return "FAIL \(name) caret" }
            let caret = view.caretRect(for: selected.start)
            let pan = CGPoint(x: view.contentOffset.x, y: 240)
            view.setContentOffset(pan, animated: false)
            view.layoutIfNeeded()
            let hitPoint = CGPoint(x: view.textContainerInset.left + view.textContainer.lineFragmentPadding,
                                   y: pan.y + 2)
            guard abs(view.contentOffset.y - pan.y) < 1, caret.height > 0,
                  let hit = view.closestPosition(to: hitPoint) else { return "FAIL \(name) pan and hit" }
            let offset = view.offset(from: view.beginningOfDocument, to: hit)
            guard offset > first.utf16.count else { return "FAIL \(name) pan did not reach later text" }
            geometry[name] = [caret.minX, caret.minY, caret.height, view.contentOffset.y, CGFloat(offset)]
            record("pan")
            let capture = UIGraphicsImageRenderer(bounds: view.bounds).image { _ in
                view.drawHierarchy(in: view.bounds, afterScreenUpdates: true)
            }
            do {
                guard let png = capture.pngData() else { return "FAIL \(name) screenshot encoding" }
                try png.write(to: URL.documentsDirectory.appending(path: "stock-parity-\(name).png"))
            } catch { return "FAIL \(name) screenshot \(error)" }
        }
        do {
            let encoder = JSONEncoder()
            encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
            try encoder.encode(trace).write(to: URL.documentsDirectory.appending(path: "stock-parity-trace.json"))
            try encoder.encode(geometry).write(to: URL.documentsDirectory.appending(path: "stock-parity-geometry.json"))
        } catch { return "FAIL stock parity evidence \(error)" }
        guard let native = trace["stock"], let rust = trace["rust"], native.count == rust.count else {
            return "FAIL stock parity trace"
        }
        for (expected, actual) in zip(native, rust) {
            guard expected.event == actual.event, expected.text.utf8.elementsEqual(actual.text.utf8),
                  expected.marked == actual.marked else { return "FAIL stock parity bytes at \(expected.event)" }
            guard expected.selection == actual.selection else {
                return "FAIL stock parity selection at \(expected.event): \(expected.selection) versus \(actual.selection)"
            }
        }
        guard let expected = geometry["stock"], let actual = geometry["rust"],
              expected.last == actual.last, zip(expected, actual).allSatisfy({ abs($0 - $1) <= 2 }) else {
            return "FAIL stock parity geometry: \(geometry)"
        }
        return "PASS stock UITextView and Rust UIKit selection, editing, native Copy/Paste, Undo/Redo, marked text, pan and hit geometry"
    }

    @MainActor private func measureEditor(useStock: Bool = false) -> String {
        guard let url = Bundle.main.url(forResource: "DotnetDemo", withExtension: "md"),
              let demo = try? String(contentsOf: url, encoding: .utf8), !demo.isEmpty
        else { return "FAIL bundle the .NET demo as DotnetDemo.md before measuring" }

        let workloads: [(id: String, label: String, text: () -> String)] = [
            ("blazor", "Blazor", { demo }),
            ("blazor128", "Blazor ×128", { String(repeating: demo, count: 128) }),
            ("crlf", "Million CRLF rows", { String(repeating: "0123456789abcd\r\n", count: 1_000_000) }),
            ("unicode", "Oversized Unicode line", { String(repeating: "café 🐝 next ", count: 1_000_000) }),
        ]
        let args = CommandLine.arguments
        let selected: [(id: String, label: String, text: () -> String)]
        if let flag = args.firstIndex(of: "--workload") {
            guard args.indices.contains(flag + 1), let workload = workloads.first(where: { $0.id == args[flag + 1] })
            else { return "FAIL supply one workload id after --workload" }
            selected = [workload]
        } else {
            selected = workloads
        }
        let input = useStock ? stock : host.editor
        let layout = useStock ? stock : host.view
        let backend = useStock ? "Stock UITextView" : "Rust UIKit"
        if useStock {
            stock.font = host.editor.font
            stock.textContainerInset = host.editor.textContainerInset
            stock.textContainer.lineFragmentPadding = host.editor.textContainer.lineFragmentPadding
            stock.autocorrectionType = .no
            stock.smartQuotesType = .no
            stock.smartDashesType = .no
        }
        let clock = ContinuousClock()
        let widths: [CGFloat] = [298, 344, 392, 366]
        let sampleCount = 24
        guard input.window != nil, input.becomeFirstResponder() else { return "FAIL mount benchmark input" }

        let directory = URL.documentsDirectory
        let timings = directory.appending(path: "measurement-samples.tsv")
        let samples: FileHandle
        do {
            try Data("workload\toperation\tsample\tmilliseconds\n".utf8).write(to: timings)
            samples = try FileHandle(forWritingTo: timings)
            try samples.seekToEnd()
        } catch { return "FAIL open timing receipt: \(error.localizedDescription)" }
        defer { try? samples.close() }

        let memory = directory.appending(path: "measurement-rss.txt")
        let memoryTimer = DispatchSource.makeTimerSource(queue: .global(qos: .utility))
        memoryTimer.schedule(deadline: .now(), repeating: .seconds(1))
        memoryTimer.setEventHandler { @Sendable in
            var usage = rusage()
            if getrusage(RUSAGE_SELF, &usage) == 0 {
                try? "\(usage.ru_maxrss)\n".write(to: memory, atomically: true, encoding: .utf8)
            }
        }
        memoryTimer.activate()
        defer { memoryTimer.cancel() }

        func layoutCaret() -> CGRect {
            layout.layoutIfNeeded()
            input.layoutIfNeeded()
            guard let selection = input.selectedTextRange else { return .null }
            return input.caretRect(for: selection.start)
        }
        func sourceSelection() -> NSRange { useStock ? stock.selectedRange : host.sourceSelection }
        func placed(_ offset: Int, at caret: CGRect) -> Bool {
            sourceSelection() == NSRange(location: offset, length: 0)
                && caret.minX.isFinite && caret.minY.isFinite && caret.height > 0
        }
        func reveal(_ offset: Int) -> Bool {
            let range = NSRange(location: offset, length: 0)
            if useStock {
                stock.selectedRange = range
                stock.scrollRangeToVisible(range)
                return true
            }
            return host.showSelection(range)
        }
        func stage(_ stage: String, workload: String) {
            try? "\(backend) \(workload): \(stage)\n".write(
                to: directory.appending(path: "measurement-stage.txt"), atomically: true, encoding: .utf8)
        }
        func milliseconds(_ elapsed: Duration) -> String {
            let parts = elapsed.components
            let value = Double(parts.seconds) * 1_000 + Double(parts.attoseconds) / 1e15
            return String(format: "%.2f", locale: Locale(identifier: "en_US_POSIX"), value)
        }
        func p95(_ values: [Duration]) -> String {
            let rank = Int(ceil(0.95 * Double(values.count))) - 1
            return milliseconds(values.sorted()[rank])
        }
        var timingWriteFailed = false
        func record(_ workload: String, _ operation: String, _ sample: Int, _ elapsed: Duration) {
            do {
                try samples.write(contentsOf: Data("\(workload)\t\(operation)\t\(sample)\t\(milliseconds(elapsed))\n".utf8))
            } catch { timingWriteFailed = true }
        }

        var rows: [String] = []
        for workload in selected {
            let name = workload.label
            let text = workload.text()
            let reference = text as NSString
            layout.bounds.size.width = widths[0]
            layout.setNeedsLayout()
            stage("open through first caret", workload: name)
            let openStart = clock.now
            if useStock {
                stock.text = text
                stock.selectedRange = NSRange(location: 0, length: 0)
            } else if !host.synchronize(source: text, selection: NSRange(location: 0, length: 0)) {
                return "FAIL \(name) open"
            }
            let firstCaret = layoutCaret()
            let open = openStart.duration(to: clock.now)
            guard placed(0, at: firstCaret) else { return "FAIL \(name) first caret layout" }
            record(name, "open", 1, open)
            var largestWindow = input.textStorage.length
            var seeks: [Duration] = []
            var inserts: [Duration] = []
            var resizes: [Duration] = []
            func boundary(near approximate: Int) -> Int {
                approximate < reference.length
                    ? reference.rangeOfComposedCharacterSequence(at: approximate).location
                    : reference.length
            }
            for sample in 1...sampleCount {
                let offset = boundary(near: (reference.length / sampleCount) * sample)
                stage("seek sample \(sample)", workload: name)
                let started = clock.now
                guard reveal(offset) else {
                    return "FAIL \(name) seek \(sample)"
                }
                let caret = layoutCaret()
                let seek = started.duration(to: clock.now)
                guard placed(offset, at: caret) else { return "FAIL \(name) seek caret \(sample)" }
                seeks.append(seek)
                record(name, "seek", sample, seek)

                stage("insert sample \(sample)", workload: name)
                let editStart = clock.now
                input.insertText("x")
                let advanced = layoutCaret()
                let insert = editStart.duration(to: clock.now)
                largestWindow = max(largestWindow, input.textStorage.length)
                guard placed(offset + 1, at: advanced) else { return "FAIL \(name) insertion caret \(sample)" }
                let inserted = useStock
                    ? stock.textStorage.attributedSubstring(from: NSRange(location: offset, length: 1)).string
                    : host.snapshot.string(in: offset..<offset + 1)
                guard inserted == "x" else { return "FAIL \(name) insertion \(sample)" }
                inserts.append(insert)
                record(name, "insert", sample, insert)
                stage("restore sample \(sample)", workload: name)
                input.deleteBackward()
                guard placed(offset, at: layoutCaret()) else { return "FAIL \(name) deletion \(sample)" }

                stage("resize sample \(sample)", workload: name)
                let resizeStart = clock.now
                let width = widths[sample % widths.count]
                layout.bounds.size.width = width
                layout.setNeedsLayout()
                let resized = layoutCaret()
                let resize = resizeStart.duration(to: clock.now)
                guard abs(input.bounds.width - width) < 1, placed(offset, at: resized) else {
                    return "FAIL \(name) resize \(sample)"
                }
                resizes.append(resize)
                record(name, "resize", sample, resize)
            }
            let selection = sourceSelection()
            var scrolls: [Duration] = []
            for sample in 0..<sampleCount {
                let previous = host.mountedSourceRange
                let previousY = input.contentOffset.y
                let fraction = sample.isMultiple(of: 2) ? 0.125 : 0.875
                stage("scroll sample \(sample + 1)", workload: name)
                let scrollStart = clock.now
                if useStock {
                    let inset = stock.adjustedContentInset
                    let top = -inset.top
                    let bottom = max(top, stock.contentSize.height + inset.bottom - stock.bounds.height)
                    stock.setContentOffset(CGPoint(x: stock.contentOffset.x,
                                                  y: top + (bottom - top) * fraction), animated: false)
                } else if !host.scroll(toDocumentFraction: fraction) {
                    return "FAIL \(name) scroll \(sample + 1)"
                }
                layout.layoutIfNeeded()
                input.layoutIfNeeded()
                let scroll = scrollStart.duration(to: clock.now)
                largestWindow = max(largestWindow, input.textStorage.length)
                guard useStock ? abs(input.contentOffset.y - previousY) > 1 : host.mountedSourceRange != previous,
                      sourceSelection() == selection,
                      input.contentOffset.y.isFinite else {
                    return "FAIL \(name) scroll window and selection \(sample + 1)"
                }
                scrolls.append(scroll)
                record(name, "scroll", sample + 1, scroll)
            }
            stage("verify exact source", workload: name)
            guard useStock ? stock.text.utf8.elementsEqual(text.utf8) : largestWindow <= 8_193 && host.snapshot.matchesText(text) else {
                return "FAIL \(name) native window bound or exact source recovery"
            }
            var usage = rusage()
            guard getrusage(RUSAGE_SELF, &usage) == 0 else { return "FAIL \(name) process RSS" }
            let digest = SHA256.hash(data: Data(text.utf8)).map { String(format: "%02x", $0) }.joined()
            rows.append("\(name), \(text.utf8.count) bytes, max \(largestWindow) mounted UTF-16 units")
            rows.append("  SHA-256 \(digest), process high-water RSS \(usage.ru_maxrss) bytes")
            rows.append("  open \(milliseconds(open)) ms")
            for (operation, times) in [("seek", seeks), ("insert", inserts), ("scroll", scrolls), ("resize", resizes)] {
                rows.append("  \(operation) p95 \(p95(times)) ms, samples in ms \(times.map(milliseconds).joined(separator: ", "))")
            }
        }
        guard !timingWriteFailed else { return "FAIL write timing samples" }
        return (["PASS \(backend) source and caret layout, \(sampleCount) samples per workload"] + rows).joined(separator: "\n")
    }

    @MainActor private func verifyCodeWrap() async -> String {
        let source = "render(firstArg, \"alpha beta gamma\", next)"
        let quote = (source as NSString).range(of: "alpha beta gamma")
        let input = host.editor
        guard input.window != nil else { return "FAIL code wrap mount" }
        func phraseFitsOnOneRow() -> Bool? {
            guard let first = input.position(from: input.beginningOfDocument, offset: quote.location),
                  let last = input.position(from: input.beginningOfDocument, offset: NSMaxRange(quote) - 1)
            else { return nil }
            return input.caretRect(for: first).minY == input.caretRect(for: last).minY
        }
        // Try a narrow range because the first fitting column depends on font metrics.
        let caret = NSRange(location: 0, length: 0)
        for width in stride(from: 160, through: 340, by: 8) {
            guard host.synchronize(source: source, selection: caret),
                  host.presentCodeLines(IndexSet(), in: host.snapshot)
            else { return "FAIL code wrap plain source" }
            host.view.bounds.size.width = CGFloat(width)
            host.view.setNeedsLayout()
            host.view.layoutIfNeeded()
            input.layoutIfNeeded()
            guard phraseFitsOnOneRow() == false else { continue }
            guard host.presentCodeLines(IndexSet(integer: 0), in: host.snapshot) else {
                return "FAIL code wrap metadata"
            }
            let deadline = ContinuousClock.now + .milliseconds(250)
            while ContinuousClock.now < deadline {
                input.layoutIfNeeded()
                if phraseFitsOnOneRow() == true, host.snapshot.matchesText(source), host.sourceSelection == caret {
                    return "PASS TextKit keeps a quoted argument on one row at width \(width) without moving the source caret."
                }
                try? await Task.sleep(for: .milliseconds(10))
            }
        }
        return "FAIL no width moved the quoted argument onto one row"
    }

    @MainActor private func verifyCodeContext() async -> String {
        let prefix = "/*\r\n" + String(repeating: "quoted, text.\r\n", count: 36_000)
        let marker = String(repeating: "alpha, beta ", count: 16) + "🐝tail"
        let text = prefix + marker + "\r\n*/\r\n" + marker
        let inside = prefix.utf16.count + 7
        let outside = prefix.utf16.count + marker.utf16.count + 6 + 7
        let selection = NSRange(location: inside, length: 3)
        let input = host.editor
        guard input.window != nil, host.synchronize(source: text, selection: selection) else {
            return "FAIL code context mount"
        }
        func presentCode() -> Bool {
            let source = host.snapshot
            return host.presentCodeLines(IndexSet(integersIn: 0..<source.lineCount), in: source)
        }
        func allows(_ at: Int) -> Bool? {
            guard host.mountedSourceRange.contains(at) else { return nil }
            let manager = input.layoutManager
            return manager.delegate?.layoutManager?(manager, shouldBreakLineByWordBeforeCharacterAt:
                at - host.mountedSourceRange.lowerBound)
        }
        func awaitContext(insideMayWrap: Bool) async -> Bool {
            let deadline = ContinuousClock.now + .seconds(5)
            while ContinuousClock.now < deadline {
                if allows(inside) == insideMayWrap && allows(outside) == true { return true }
                try? await Task.sleep(for: .milliseconds(10))
            }
            return false
        }
        guard presentCode(), await awaitContext(insideMayWrap: false),
              host.sourceSelection == selection, host.snapshot.matchesText(text)
        else {
            return "FAIL contextual TextKit restrictions, inside \(String(describing: allows(inside))), outside \(String(describing: allows(outside))), mounted \(host.mountedSourceRange), selection \(host.sourceSelection), input \(input.selectedRange)"
        }
        let base = host.snapshot
        guard host.replaceBatch([EditorReplacement(range: 0..<2, text: "ok")], in: base),
              host.showSelection(selection), presentCode(), await awaitContext(insideMayWrap: true),
              host.sourceSelection == selection, host.snapshot.matchesText("ok" + String(text.dropFirst(2)))
        else { return "FAIL contextual TextKit reflow after editing the opener" }
        return "PASS UIKit retained lexical wrapping context, source selection and CRLF after a distant edit."
    }

    @MainActor private func verifyCodeLongLine() async -> String {
        let body = String(repeating: "quoted, 🐝 next ", count: 8_000)
        let suffix = "end, still quoted\", next)"
        let text = "call(\"" + body + suffix
        let sourceUnits = text as NSString
        let initial = sourceUnits.range(of: "🐝").location
        let later = sourceUnits.range(of: "still quoted").location
        let outside = sourceUnits.range(of: "next)", options: .backwards).location
        let input = host.editor
        let firstSelection = NSRange(location: initial, length: 2)
        guard input.window != nil, host.synchronize(source: text, selection: firstSelection),
              host.presentCodeLines(IndexSet(integer: 0), in: host.snapshot)
        else { return "FAIL oversized code line mount" }
        func allows(_ at: Int) -> Bool? {
            guard host.mountedSourceRange.contains(at) else { return nil }
            let manager = input.layoutManager
            return manager.delegate?.layoutManager?(manager, shouldBreakLineByWordBeforeCharacterAt:
                at - host.mountedSourceRange.lowerBound)
        }
        func awaitProtected(_ at: Int, outside: Int? = nil) async -> Bool {
            let deadline = ContinuousClock.now + .seconds(5)
            while ContinuousClock.now < deadline {
                if allows(at) == false, outside.map({ allows($0) == true }) ?? true { return true }
                try? await Task.sleep(for: .milliseconds(10))
            }
            return false
        }
        guard host.mountedSourceRange.lowerBound == 0,
              host.mountedSourceRange.upperBound < sourceUnits.length,
              await awaitProtected(initial), host.sourceSelection == firstSelection
        else { return "FAIL lexical context at the start of a partial code window" }
        let lastSelection = NSRange(location: later, length: 5)
        guard host.showSelection(lastSelection), await awaitProtected(later, outside: outside),
              host.mountedSourceRange.lowerBound > 0, host.mountedSourceRange.count <= 8_192,
              host.sourceSelection == lastSelection, host.snapshot.matchesText(text)
        else { return "FAIL lexical context after seeking past the hidden quote opener" }
        return "PASS UIKit retained code breaks and selection in bounded windows of a \(sourceUnits.length)-unit line."
    }

    @MainActor private func verifyWrapWindow() -> String {
        let source = String(repeating: "x", count: 150_000) + "🐝 exact tail"
        let input = host.editor
        let selection = NSRange(location: 2, length: 3)
        guard input.window != nil, host.synchronize(source: source, selection: selection) else { return "FAIL wrap window mount" }
        host.view.bounds.size.width = 346
        host.view.setNeedsLayout()
        host.view.layoutIfNeeded()
        input.layoutIfNeeded()
        let old = host.mountedSourceRange
        let offsets = [6_680, 6_693, 6_727, 6_770, 6_816]
        func points() -> [CGPoint] {
            offsets.compactMap { offset in
                guard host.mountedSourceRange.contains(offset),
                      let position = input.position(from: input.beginningOfDocument,
                                                    offset: offset - host.mountedSourceRange.lowerBound) else { return nil }
                return input.caretRect(for: position).origin
            }
        }
        let before = points()
        func moveToWindowEdge(forward: Bool) {
            let top = -input.adjustedContentInset.top
            let bottom = input.contentSize.height + input.adjustedContentInset.bottom - input.bounds.height
            host.scrollViewWillBeginDragging(input)
            input.setContentOffset(CGPoint(x: 0, y: forward ? bottom - 5 : top + 5), animated: false)
            host.scrollViewDidScroll(input)
        }
        guard before.count == offsets.count, input.contentSize.height > 2 * input.bounds.height else {
            return "FAIL wrapped overlap fixture"
        }
        moveToWindowEdge(forward: true)
        let next = host.mountedSourceRange
        let after = points()
        guard next.lowerBound > old.lowerBound, next.upperBound > old.upperBound, next.count <= 8192,
              let firstBefore = before.first, let firstAfter = after.first, after.count == before.count else {
            return "FAIL shift inside oversized line (\(old) -> \(next))"
        }
        guard zip(before, after).allSatisfy({ original, current in
            abs(original.x - current.x) <= 1 && abs((original.y - firstBefore.y) - (current.y - firstAfter.y)) <= 1
        }) else { return "FAIL the shared text changed wrap columns (\(old) -> \(next), \(before) -> \(after))" }
        moveToWindowEdge(forward: true)
        let further = host.mountedSourceRange
        guard further.lowerBound > next.lowerBound, further.upperBound > next.upperBound else {
            return "FAIL a second forward shift (\(next) -> \(further))"
        }
        moveToWindowEdge(forward: false)
        guard host.mountedSourceRange == next, points() == after else {
            return "FAIL return to the first shifted window (\(further) -> \(host.mountedSourceRange), expected \(next))"
        }
        moveToWindowEdge(forward: false)
        guard host.mountedSourceRange == old, points() == before else {
            return "FAIL return to the opening window (\(next) -> \(host.mountedSourceRange), expected \(old))"
        }
        guard host.sourceSelection == selection, host.snapshot.matchesText(source) else { return "FAIL shifted source or selection" }
        return "PASS UIKit kept the native wrapped rows across two forward shifts and two backward shifts inside a \(source.utf16.count)-unit line"
    }

    @MainActor private func verifyWrapResize() -> String {
        let source = String(repeating: "alpha bravo café 🐝 delta echo ", count: 6_200)
        let input = host.editor
        let selection = NSRange(location: 3, length: 2)
        func resize(_ width: CGFloat) {
            host.view.bounds.size.width = width
            host.view.setNeedsLayout()
            host.view.layoutIfNeeded()
            input.layoutIfNeeded()
        }
        func caretY(_ offset: Int) -> CGFloat? {
            guard let position = input.position(from: input.beginningOfDocument,
                                                offset: offset - host.mountedSourceRange.lowerBound) else { return nil }
            return input.caretRect(for: position).minY - input.contentOffset.y
        }
        guard input.window != nil, host.synchronize(source: source, selection: selection) else { return "FAIL wrap mount" }
        resize(360)
        guard host.scroll(toDocumentFraction: 0.52) else { return "FAIL seek into wrapped line" }
        host.scrollViewWillBeginDragging(input)
        input.setContentOffset(CGPoint(x: input.contentOffset.x, y: input.contentOffset.y + 3), animated: false)
        let mounted = host.mountedSourceRange
        let literal = input.text
        guard mounted.lowerBound > 0, mounted.count <= 8192 else { return "FAIL unbounded wrap fixture" }
        for width: CGFloat in [272, 420] {
            guard let offset = host.topVisibleSourceOffset, let before = caretY(offset) else { return "FAIL capture reading position" }
            resize(width)
            guard input.bounds.width == width, host.mountedSourceRange == mounted, input.text == literal,
                  let after = caretY(offset), abs(before - after) <= 1 else {
                return "FAIL reading position on resize (source \(offset), old y \(before), new y \(caretY(offset) ?? .nan))"
            }
        }
        guard host.sourceSelection == selection, host.snapshot.matchesText(source) else { return "FAIL wrap source or selection" }
        return "PASS UIKit retained the reading position and offscreen selection while reflowing a \(source.utf16.count)-unit line in an \(mounted.count)-unit window"
    }

    @MainActor private func verify() -> String {
        let input = host.editor
        let before = host.snapshot
        let sample = "café 😀 original\r\n"
        guard input.window != nil, input.becomeFirstResponder(), input.text.hasPrefix(sample),
              input.text.utf16.count <= 8192, before.length == 120_000 * sample.utf16.count else { return "FAIL mount" }
        let target = 100_000
        guard let line = before.line(target), host.showLine(target), host.sourceSelection.location == line.lowerBound,
              input.text.utf16.count <= 8192 else { return "FAIL seek" }
        input.insertText("!")
        let after = host.snapshot
        guard !after.matches(before), after.string(in: line.lowerBound..<(line.upperBound + 1)) == "!" + sample,
              after.string(in: 0..<sample.utf16.count) == sample else { return "FAIL edit: \(String(describing: after.string(in: line.lowerBound..<(line.upperBound + 1))))" }
        guard let undo = input.undoManager, undo.canUndo else { return "FAIL undo registration" }
        undo.undo()
        guard host.snapshot.hasSameText(as: before) else { return "FAIL undo bytes" }
        guard undo.canRedo else { return "FAIL redo registration" }
        undo.redo()
        guard host.snapshot.hasSameText(as: after) else { return "FAIL redo bytes" }
        let restored = host.snapshot
        input.setMarkedText("候補", selectedRange: NSRange(location: 2, length: 0))
        guard input.markedTextRange != nil, host.snapshot.matches(restored),
              !undo.canUndo, !host.showLine(0), !host.scroll(toDocumentFraction: 0.8) else { return "FAIL preview" }
        undo.undo()
        guard host.snapshot.matches(restored), input.markedTextRange != nil else { return "FAIL undo during composition" }
        input.unmarkText()
        guard host.snapshot.string(in: line.lowerBound..<(line.upperBound + 3)) == "!候補" + sample,
              input.markedTextRange == nil else { return "FAIL composition commit" }
        let committed = host.snapshot
        let committedSelection = host.sourceSelection
        host.permitsEdit = { false }
        input.insertText("blocked")
        undo.undo()
        guard host.snapshot.matches(committed), !input.text.contains("blocked"), !undo.canUndo else { return "FAIL permission" }
        guard host.showLine(0), input.text.hasPrefix(sample), host.sourceSelection.location == 0,
              host.snapshot.matches(committed) else { return "FAIL anchor restore" }
        host.permitsEdit = { true }
        guard undo.canUndo else { return "FAIL undo after permission change" }
        input.insertText("+")
        let both = host.snapshot
        guard both.string(in: 0..<(sample.utf16.count + 1)) == "+" + sample else { return "FAIL opening edit" }
        undo.undo()
        guard host.snapshot.hasSameText(as: committed), host.sourceSelection.location == 0 else { return "FAIL opening undo" }
        undo.undo()
        guard host.snapshot.hasSameText(as: restored),
              host.sourceSelection == NSRange(location: line.lowerBound + 1, length: 0),
              input.text.utf16.count <= 8192 else { return "FAIL distant undo" }
        undo.redo()
        guard host.snapshot.hasSameText(as: committed), host.sourceSelection == committedSelection else { return "FAIL distant redo" }
        undo.redo()
        guard host.snapshot.hasSameText(as: both),
              host.sourceSelection == NSRange(location: 1, length: 0) else { return "FAIL opening redo" }
        undo.undo()
        input.insertText("?")
        guard !undo.canRedo, host.snapshot.string(in: 0..<1) == "?" else { return "FAIL redo branch" }
        if let failure = verifyScrolling(in: input, sampleUnits: sample.utf16.count) { return failure }
        if let failure = verifyDocumentIndicator(in: input) { return failure }
        return "PASS bounded SwiftUI source, anchored scrolling, whole-document indicator, cross-window Undo and Redo, IME and edit guard"
    }

    @MainActor private func verifyScrolling(in input: UITextView, sampleUnits: Int) -> String? {
        let source = host.snapshot
        let selection = host.sourceSelection
        func edge(_ trailing: Bool) -> CGFloat {
            if trailing { return input.contentSize.height + input.adjustedContentInset.bottom - input.bounds.height }
            return -input.adjustedContentInset.top
        }
        func cross(_ trailing: Bool) -> Int? {
            input.layoutIfNeeded()
            input.delegate = nil
            input.setContentOffset(CGPoint(x: 0, y: edge(trailing)), animated: false)
            let before = host.topVisibleSourceOffset
            input.delegate = host
            host.scrollViewDidScroll(input)
            guard let before, let after = host.topVisibleSourceOffset,
                  abs(before - after) <= sampleUnits, input.text.utf16.count <= 8192,
                  host.snapshot.matches(source), host.sourceSelection == selection,
                  input.isFirstResponder else { return nil }
            return after
        }
        guard let first = cross(true), first > 4_000,
              let second = cross(true), second > first + 4_000,
              let third = cross(true), third > second + 4_000,
              let reverse = cross(false), reverse < third - 1_000,
              let earlier = cross(false), earlier < reverse - 1_000 else { return "FAIL scroll anchor" }
        input.setContentOffset(CGPoint(x: 0, y: edge(true)), animated: false)
        guard let advanced = host.topVisibleSourceOffset, advanced > earlier,
              input.contentOffset.y < edge(true) - input.bounds.height / 2,
              host.sourceSelection == selection else { return "FAIL UIKit scroll delegate" }
        input.insertText("~")
        let edited = host.snapshot
        guard edited.string(in: 0..<2) == "?~", host.sourceSelection.location == 2,
              edited.string(in: (earlier + 1)..<(earlier + 2)) == source.string(in: earlier..<(earlier + 1)) else {
            return "FAIL offscreen caret input"
        }
        return nil
    }

    @MainActor private func verifyDocumentIndicator(in input: UITextView) -> String? {
        let source = host.snapshot
        let selection = host.sourceSelection
        let width = input.bounds.width
        guard host.scroll(toDocumentFraction: 0) else { return "FAIL initial document seek" }
        host.view.layoutIfNeeded()
        guard let indicator = host.view.subviews.first(where: { $0.accessibilityIdentifier == "hickory.documentPosition" }),
              indicator.isAccessibilityElement, indicator.accessibilityTraits.contains(.adjustable),
              !indicator.isHidden, !input.showsVerticalScrollIndicator,
              let thumb = indicator.subviews.first else { return "FAIL document indicator mount" }
        indicator.layoutIfNeeded()
        let startY = thumb.frame.minY
        indicator.accessibilityIncrement()
        host.view.layoutIfNeeded()
        guard let tenth = host.topVisibleSourceOffset, abs(tenth - source.length / 10) < 500,
              host.sourceSelection == selection else { return "FAIL accessibility scroll increment" }
        indicator.accessibilityDecrement()
        host.view.layoutIfNeeded()
        guard (host.topVisibleSourceOffset ?? source.length) < 100 else { return "FAIL accessibility scroll decrement" }
        guard host.scroll(toDocumentFraction: 0.8),
              let eighth = host.topVisibleSourceOffset, abs(eighth - source.length * 8 / 10) < 100,
              input.text.utf16.count <= 8192, host.scroll(toDocumentFraction: 1) else { return "FAIL distant document seek" }
        host.view.layoutIfNeeded()
        indicator.layoutIfNeeded()
        let endLabel = 1.0.formatted(.percent.precision(.fractionLength(0)))
        guard indicator.accessibilityValue == endLabel, thumb.frame.minY > startY + indicator.bounds.height / 2,
              let last = host.topVisibleSourceOffset, last > source.length - 2_000,
              host.scroll(toDocumentFraction: 0), host.topVisibleSourceOffset == 0,
              input.bounds.width == width, host.sourceSelection == selection,
              input.isFirstResponder, host.snapshot.matches(source) else { return "FAIL document seek endpoints" }
        return nil
    }
</host:copy>

Run the replica mode with two independently mounted editors. Queue their
local updates so both can edit before receiving the other update. Check
the exact source, the right editor's reading position, local Yrs history
and the candidate boundary with both duplicate and new updates. Check a
peer caret in the mounted window, after an edit before it, while offscreen
and after the transport removes it.

For a live transport fault, launch with `--room ENDPOINT --room-fault-proxy URL`.
Keep the first editor on the direct endpoint and send the second through
the relay. When `Documents/room-stall` appears, the relay stops forwarding
room frames and answering pings. Hold that fault across reconnect attempts
until `Documents/room-resume` appears. The witness waits for the room to
report itself offline, edits in both editors, then reopens the relay.
Both mounted editors must converge and the peer caret must appear.
Save the merged source and a window capture while that caret is visible.
Undo and Redo in the recovered editor must preserve the other editor's change.
Use a disposable room and a fresh marker state for each launch.

<host:copy id="editor-swiftui-uikit-replica-witness">
    #if HICKORY_EDITOR_COLLABORATION
    private var roomEndpoint: URL? { roomURL(after: "--room") }

    private func roomURL(after flag: String) -> URL? {
        let args = CommandLine.arguments
        guard let index = args.firstIndex(of: flag), args.indices.contains(index + 1),
              let url = URL(string: args[index + 1]), url.host != nil,
              url.scheme == "ws" || url.scheme == "wss" else { return nil }
        return url
    }

    @MainActor private func verifyRoom(_ endpoint: URL, faultProxy: URL?) async -> String {
        let seed = "one 😀\r\nsecond line\r\n"
        let combined = "!one 😀\r\nsecond line?\r\n"
        let selection = NSRange(location: 1, length: 2)
        let a = preview.editor, b = right.editor
        guard a.window != nil, b.window === a.window, a.becomeFirstResponder(),
              preview.showSelection(selection),
              let roomA = RustEditorRoom(surface: preview, endpoint: endpoint, adoptingSavedSource: preview.snapshot),
              let roomB = RustEditorRoom(surface: right, endpoint: faultProxy ?? endpoint) else { return "FAIL live room mount" }

        func wait(_ condition: () -> Bool) async -> Bool {
            let deadline = ContinuousClock.now.advanced(by: .seconds(faultProxy == nil ? 10 : 25))
            while !condition() {
                guard ContinuousClock.now < deadline, roomA.state != .failed, roomB.state != .failed else { return false }
                try? await Task.sleep(for: .milliseconds(20))
            }
            return true
        }

        a.insertText("blocked")
        b.insertText("blocked")
        guard preview.snapshot.matchesText(seed), right.snapshot.length == 0 else { return "FAIL live room initial write guard" }
        guard await wait({ roomA.state == .synced && roomB.state == .synced }),
              preview.snapshot.matchesText(seed), right.snapshot.matchesText(seed),
              preview.sourceSelection == selection, preview.editor === a,
              b.becomeFirstResponder(), right.showSelection(NSRange(location: seed.utf16.count - 2, length: 0)),
              await wait({ preview.peerCaretOffset(clientID: 2) == seed.utf16.count - 2 }) else {
            return "FAIL live room admission or presence (\(roomA.state), \(roomB.state))"
        }
        if faultProxy == nil {
            roomB.suspend()
        } else {
            do { try Data().write(to: URL.documentsDirectory.appending(path: "room-stall"), options: .atomic) }
            catch { return "FAIL signal live room stall: \(error.localizedDescription)" }
        }
        guard await wait({ roomB.state == .offline }), roomA.state == .synced,
              a.becomeFirstResponder(), preview.showLine(0) else {
            return "FAIL live room fault detection (\(roomA.state), \(roomB.state))"
        }
        a.insertText("!")
        guard b.becomeFirstResponder() else { return "FAIL offline input focus" }
        b.insertText("?")
        guard preview.snapshot.matchesText("!" + seed),
              right.snapshot.matchesText("one 😀\r\nsecond line?\r\n") else { return "FAIL offline editing" }
        if faultProxy == nil {
            roomB.resume()
        } else {
            do { try Data().write(to: URL.documentsDirectory.appending(path: "room-resume"), options: .atomic) }
            catch { return "FAIL release live room stall: \(error.localizedDescription)" }
        }
        func merged(_ expected: String) -> Bool {
            roomA.state == .synced && roomB.state == .synced &&
                preview.snapshot.matchesText(expected) && right.snapshot.matchesText(expected)
        }
        guard await wait({ merged(combined) }), preview.editor === a, right.editor === b,
              b.window === a.window, b.isFirstResponder,
              await wait({
                  preview.view.layoutIfNeeded()
                  return preview.peerCaretOffset(clientID: 2) == combined.utf16.count - 2 &&
                      (preview.peerCaretFrame(clientID: 2)?.height ?? 0) > 0
              }) else { return "FAIL reconnection or revised presence (\(roomA.state), \(roomB.state))" }
        if faultProxy != nil {
            guard let window = a.window, let frame = preview.peerCaretFrame(clientID: 2),
                  let source = preview.snapshot.string(in: 0..<preview.snapshot.length) else {
                return "FAIL recovered room capture state"
            }
            let caret = preview.view.convert(frame, to: window)
            let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
                window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
            }
            do {
                guard let png = image.pngData() else { return "FAIL encode recovered room viewport" }
                try png.write(to: URL.documentsDirectory.appending(path: "room-merged.png"), options: .atomic)
                let state: [String: Any] = ["source": source, "peerOffset": combined.utf16.count - 2,
                    "caretInWindow": [caret.minX, caret.minY, caret.width, caret.height]]
                try JSONSerialization.data(withJSONObject: state).write(
                    to: URL.documentsDirectory.appending(path: "room-merged.json"), options: .atomic)
            } catch { return "FAIL save recovered room capture: \(error.localizedDescription)" }
        }
        guard let undo = b.undoManager, undo.canUndo else { return "FAIL recovered room Undo registration" }
        undo.undo()
        guard await wait({ merged("!" + seed) }), undo.canRedo else { return "FAIL recovered room actor-local Undo" }
        undo.redo()
        guard await wait({ merged(combined) }) else { return "FAIL recovered room actor-local Redo" }
        await roomB.close()
        guard await wait({ preview.peerCaretOffset(clientID: 2) == nil }) else { return "FAIL live room presence departure" }
        b.insertText("blocked")
        guard right.snapshot.matchesText(combined), roomB.state == .closed else { return "FAIL live room closed write guard" }
        await roomA.close()
        let recovery = faultProxy == nil ? "suspended transport" : "stalled live transport"
        return "PASS mounted iOS WebSocket room, \(recovery), offline edits, actor-local Undo/Redo, relative presence and departure"
    }

    @MainActor private func verifyReplicas() -> String {
        let a = left.editor, b = right.editor
        guard a.window != nil, a.window === b.window, a.becomeFirstResponder() else { return "FAIL mounted replicas" }
        var aUpdates: [Data] = [], bUpdates: [Data] = []
        var remoteChanges = 0
        left.didProduceUpdate = { aUpdates.append($0) }
        right.didProduceUpdate = { bUpdates.append($0) }
        right.didApplyRemote = { _, _ in remoteChanges += 1 }
        let row = "café 😀 original\r\n"
        let chunk = String(repeating: row, count: 230)
        for _ in 0..<3 { a.insertText(chunk) }
        guard aUpdates.count == 3, aUpdates.allSatisfy({ right.applyRemote($0) }),
              left.snapshot.hasSameText(as: right.snapshot), right.snapshot.lineCount == 691,
              b.text.utf16.count <= 8192, bUpdates.isEmpty, remoteChanges == 3 else { return "FAIL replica seed" }
        aUpdates.removeAll()
        var published: Data?
        left.didChangeCaret = { published = $0 }
        guard left.showLine(599), let peer = left.localCaretPosition, published == peer else { return "FAIL local caret publication" }
        let peerOffset = left.sourceSelection.location
        guard right.scroll(toDocumentFraction: Double(peerOffset) / Double(right.snapshot.length)),
              right.showLine(600) else { return "FAIL peer viewport setup" }
        right.setPeerCaret(clientID: 1, relativePosition: peer)
        right.setPeerCaret(clientID: 2, relativePosition: peer)
        right.view.layoutIfNeeded()
        guard right.peerCaretOffset(clientID: 1) == peerOffset, right.peerCaretOffset(clientID: 2) == nil,
              let caretBefore = right.peerCaretFrame(clientID: 1), caretBefore.height > 0 else { return "FAIL mounted peer caret" }
        guard left.showLine(0), a.becomeFirstResponder() else { return "FAIL first peer anchor" }
        let lead = "peer\r\n"
        a.insertText(lead)
        guard let leadingEdit = aUpdates.popLast(), b.becomeFirstResponder(), right.showLine(600) else { return "FAIL first peer edit" }
        b.insertText("local-")
        guard let ownEdit = bUpdates.popLast(), let viewport = right.topVisibleSourceOffset else { return "FAIL second peer edit" }
        let originalSelection = right.sourceSelection.location
        guard left.applyRemote(ownEdit), right.applyRemote(leadingEdit),
              left.snapshot.hasSameText(as: right.snapshot), bUpdates.isEmpty,
              right.sourceSelection.location == originalSelection + lead.utf16.count,
              let moved = right.topVisibleSourceOffset, abs(moved - viewport - lead.utf16.count) <= row.utf16.count,
              b.text.utf16.count <= 8192 else { return "FAIL merged replicas or relative viewport" }
        right.view.layoutIfNeeded()
        guard right.peerCaretOffset(clientID: 1) == peerOffset + lead.utf16.count,
              let caretAfter = right.peerCaretFrame(clientID: 1),
              abs(caretAfter.minY - caretBefore.minY) <= 2 else { return "FAIL translated peer caret" }
        let merged = right.snapshot
        guard let undo = b.undoManager, undo.canUndo else { return "FAIL replica undo registration" }
        undo.undo()
        guard let inverse = bUpdates.popLast(), left.applyRemote(inverse),
              left.snapshot.hasSameText(as: right.snapshot),
              right.snapshot.matchesText(lead + String(repeating: chunk, count: 3)) else { return "FAIL undo kept peer edit" }
        undo.redo()
        guard let replay = bUpdates.popLast(), left.applyRemote(replay),
              left.snapshot.hasSameText(as: merged), right.snapshot.hasSameText(as: merged) else { return "FAIL replica redo" }
        guard a.becomeFirstResponder(), left.showLine(0) else { return "FAIL remote composition preparation" }
        a.insertText("next-")
        guard let pending = aUpdates.popLast(), b.becomeFirstResponder() else { return "FAIL remote composition update" }
        let beforeMark = right.snapshot
        b.setMarkedText("候補", selectedRange: NSRange(location: 2, length: 0))
        right.view.layoutIfNeeded()
        guard b.markedTextRange != nil, right.applyRemote(leadingEdit),
              b.markedTextRange != nil, right.snapshot.matches(beforeMark), right.peerCaretFrame(clientID: 1) == nil,
              remoteChanges == 4 else { return "FAIL duplicate during composition" }
        guard right.applyRemote(pending), b.markedTextRange == nil,
              right.snapshot.hasSameText(as: left.snapshot), bUpdates.isEmpty,
              remoteChanges == 5, b.isFirstResponder else { return "FAIL remote composition isolation" }
        let selection = right.sourceSelection
        guard let translated = right.peerCaretOffset(clientID: 1), right.scroll(toDocumentFraction: 0) else { return "FAIL offscreen setup" }
        right.view.layoutIfNeeded()
        guard right.peerCaretOffset(clientID: 1) == translated, right.peerCaretFrame(clientID: 1) == nil,
              right.scroll(toDocumentFraction: Double(translated) / Double(right.snapshot.length)) else { return "FAIL offscreen peer caret" }
        right.view.layoutIfNeeded()
        guard right.peerCaretFrame(clientID: 1) != nil, right.sourceSelection == selection,
              b.isFirstResponder else { return "FAIL restored peer caret" }
        right.setPeerCaret(clientID: 1, relativePosition: nil)
        right.view.layoutIfNeeded()
        guard right.peerCaretFrame(clientID: 1) == nil, right.peerCaretOffset(clientID: 1) == nil else { return "FAIL peer departure" }
        right.setPeerCaret(clientID: 1, relativePosition: peer)
        right.view.layoutIfNeeded()
        guard right.peerCaretFrame(clientID: 1) != nil, right.peerCaretOffset(clientID: 1) == translated else { return "FAIL peer rejoin" }
        return "PASS mounted iOS Yrs replicas, visible peer cursors, departure and rejoin, relative viewport and selection, local Undo and Redo, and IME isolation"
    }
    #endif
}
</host:copy>

The fixture uses a separate bundle identifier so installing it on a booted
simulator leaves the Simple app alone.

<host:copy id="editor-swiftui-uikit-witness-app">
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>com.hickorydocs.editor.ioswitness</string>
<key>CFBundleExecutable</key><string>HickoryEditorWitness</string>
<key>CFBundleName</key><string>Hickory Editor Witness</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>CFBundleShortVersionString</key><string>1.0</string>
<key>MinimumOSVersion</key><string>17.0</string>
<key>UILaunchScreen</key><dict/>
<key>UIDeviceFamily</key><array><integer>1</integer><integer>2</integer></array>
</dict></plist>
</host:copy>

Use a booted iOS simulator with full Xcode selected. Build the Rust archive
for the simulator and link the witness to the same Swift source as the package.

```sh
rustup target add aarch64-apple-ios-sim
CARGO_TARGET_DIR=target/editor-ios cargo rustc --release --locked -p hick-editor --features ffi --target aarch64-apple-ios-sim --lib --crate-type staticlib
fixture=$(mktemp -d "$PWD/target/editor-ios-check.XXXXXX")
app="$fixture/HickoryEditorWitness.app"
mkdir -p "$app"
cp crates/hick-editor/examples/ios/Info.plist "$app/Info.plist"
xcrun --sdk iphonesimulator swiftc -target arm64-apple-ios17.0-simulator -swift-version 6 -parse-as-library \
  -I crates/hick-editor/include -L target/editor-ios/aarch64-apple-ios-sim/release \
  crates/hick-editor/apple/RustEditor.swift crates/hick-editor/examples/ios/Witness.swift \
  -o "$app/HickoryEditorWitness"
codesign --force --sign - "$app"
xcrun simctl install booted "$app"
xcrun simctl launch --terminate-running-process booted com.hickorydocs.editor.ioswitness
```

After launch, the app writes its verdict to `Documents/result.txt`. Find
its data directory with `xcrun simctl get_app_container booted com.hickorydocs.editor.ioswitness data`.
This replay uses UIKit input APIs.
Pass `--code-context` to the launch command to check the native break
delegate on a 36,000-line region, then edit the distant comment opener and
recheck the restrictions, selection, and exact CRLF source.

To measure the editor, copy `examples/projects/blazor-todos/README.md` into
the app bundle as `DotnetDemo.md` before signing and installing it. Append
`--measure-editor` to the launch and read `Documents/result.txt`. Each workload
reports its source bytes, maximum native text length, initial layout, and
p95 seek, insertion, and resize times over 24 samples. The timed interval
ends at native caret geometry. It excludes file I/O, rich markup parsing,
asynchronous wrapping metadata, and display presentation.

For the replica fixture, build the same simulator archive with
`--features ffi,collaboration`, pass `-D HICKORY_EDITOR_COLLABORATION` to
`swiftc`, and append `--replicas` to the app launch. Swift package clients
set `HICKORY_EDITOR_COLLABORATION=1` and link the collaboration archive for
their target. The two-editor fixture delivers Yrs packets in process.
To exercise live sync, use `--room` followed by a disposable document's
WebSocket URL. Seed it with `one 😀` and `second line`, each ending in
CRLF. The replay joins with a saved preview, edits during a disconnect,
then confirms both snapshots and the peer's departure.

## Compare mounted views and measure the viewport

The driver mounts either a stock AppKit editor or the SwiftUI component.
Both use the same font, window size, appearance and input sequence. The
reference-only build still works without the Rust linker and SwiftUI host.

<host:copy id="editor-appkit-surfaces">
import AppKit
#if HICKORY_RUST_HOST
import HickoryRustEditor
import SwiftUI
#endif

@MainActor
private struct Surface {
    let container: NSView
    let editor: NSView
    let scroll: NSScrollView
    let placeCaret: (Int) -> Void
    let readState: () -> (String, NSRange)
    let selection: () -> NSRange

    static func make(text: String, rust: Bool) throws -> Self {
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        if rust {
            #if HICKORY_RUST_HOST
            guard let surface = RustEditorSurface(text: text, font: font) else { throw CaptureError.focus }
            let host = NSHostingView(rootView: RustEditor(surface: surface))
            host.sizingOptions = []
            return Self(
                container: host, editor: surface.editor, scroll: surface.scroll,
                placeCaret: { surface.editor.setCaret($0) },
                readState: {
                    let snapshot = surface.editor.document.snapshot()
                    return (snapshot.string(in: 0..<snapshot.length)!, surface.editor.sourceSelection)
                },
                selection: { surface.editor.sourceSelection }
            )
            #else
            throw CaptureError.rustUnavailable
            #endif
        }
        let scroll = NSTextView.scrollableTextView()
        guard let editor = scroll.documentView as? NSTextView else { throw CaptureError.focus }
        editor.isRichText = false
        editor.isAutomaticQuoteSubstitutionEnabled = false
        editor.isAutomaticDashSubstitutionEnabled = false
        editor.isAutomaticTextReplacementEnabled = false
        editor.isContinuousSpellCheckingEnabled = false
        editor.string = text
        editor.font = font
        return Self(
            container: scroll, editor: editor, scroll: scroll,
            placeCaret: {
                let range = NSRange(location: $0, length: 0)
                editor.setSelectedRange(range)
                editor.scrollRangeToVisible(range)
            },
            readState: { (editor.string, editor.selectedRange()) },
            selection: { editor.selectedRange() }
        )
    }
}

</host:copy>

A trace captures each step's text, UTF-16 selection and scroll origin alongside
a screenshot. The backing scale and macOS version identify the reference
environment.

<host:copy id="editor-appkit-capture-types">
private struct Step: Encodable {
    let action: String
    let text: String
    let selectionUTF16: [Int]
    let scrollOrigin: [CGFloat]
    let image: String
}

private struct Capture: Encodable {
    let macOS: String
    let backingScale: CGFloat
    let viewSize: [CGFloat]
    let steps: [Step]
}

private enum CaptureError: LocalizedError {
    case focus
    case rustUnavailable
    case keyEvent
    case bitmap
    case keyboardReplay
    case benchmarkReplay
    case editBoundary(String)

    var errorDescription: String? {
        switch self {
        case .rustUnavailable: "Build the SwiftUI comparison target to capture the Rust host."
        case .focus: "AppKit did not assign the text view as first responder."
        case .keyEvent: "AppKit could not create the recorded key event."
        case .bitmap: "AppKit could not render the editor viewport."
        case .benchmarkReplay: "A measured key event did not move the caret as expected."
        case .keyboardReplay: "The AppKit replay did not produce the expected editing transitions."
        case .editBoundary(let stage): "The embedded editor failed the \(stage) check."
        }
    }
}

</host:copy>

Drive the editor through the window's responder chain. Calling an editing
method directly would skip the platform key interpretation this fixture
compares. The text view receives focus within an inactive fixture app.

<host:copy id="editor-appkit-capture-replay">
@main
struct AppKitReference {
    @MainActor
    static func main() async {
        var arguments = Array(CommandLine.arguments.dropFirst())
        if (2...3).contains(arguments.count), arguments[0] == "--verify-pointer-selection" {
            do { try verifyPointerSelection(in: URL(fileURLWithPath: arguments[1]), scenario: arguments.dropFirst(2).first) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, ["--record-native-composition", "--verify-composition"].contains(arguments[0]) {
            do { try recordComposition(in: URL(fileURLWithPath: arguments[1]), rust: arguments[0] == "--verify-composition") }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-composition-parity" {
            do { try verifyCompositionParity(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, ["--verify-words", "--verify-vertical"].contains(arguments[0]) {
            do { try verifyNavigation(in: URL(fileURLWithPath: arguments[1]), vertical: arguments[0] == "--verify-vertical") }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        #if HICKORY_EDITOR_COLLABORATION
        if arguments.count == 4, arguments[0] == "--verify-browser-peer",
           let endpoint = URL(string: arguments[1]), let client = UInt32(arguments[2]) {
            do { try await verifyBrowserPeer(endpoint, client: client, in: URL(fileURLWithPath: arguments[3])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if (3...4).contains(arguments.count), arguments[0] == "--verify-room", let endpoint = URL(string: arguments[1]) {
            do {
                let proxy = arguments.count == 4 ? URL(string: arguments[3]) : nil
                guard arguments.count == 3 || proxy != nil else { throw CaptureError.editBoundary("invalid proxy endpoint") }
                try await verifyRoom(endpoint, in: URL(fileURLWithPath: arguments[2]), interrupting: proxy)
            }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-collaboration" {
            do { try verifyCollaboration(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        #endif
        #if HICKORY_RUST_HOST
        if arguments == ["--verify-style-index"] {
            do { try await verifyStyleIndex() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-hover-geometry"] {
            do { try await verifyHoverGeometry() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-text-drop"] {
            do { try verifyTextDrop() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-long-line" {
            do { try verifyLongLine(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-horizontal-metrics" {
            do { try await verifyHorizontalMetrics(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-horizontal-tabs" {
            do { try await verifyHorizontalTabs(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-accessibility"] {
            do { try verifyAccessibility() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-caret" {
            do { try await verifyCaret(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-wrapped-composition" {
            do { try await verifyWrappedComposition(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-prose-edit"] {
            do { try verifyProseEdit() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-code-context"] {
            do { try await verifyCodeContext() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-wrap-cache"] {
            do { try await verifyWrapCache() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-wrap-reuse"] {
            do { try await verifyWrapReuse() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-wrap-scroll-reuse"] {
            do { try await verifyWrapScrollReuse() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--measure-wrap-start"] {
            do { try await benchmarkWrapStart() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--measure-wrap-resize"] {
            do { try await benchmarkWrapResize() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 3, arguments[0] == "--measure-wrap", let copies = Int(arguments[2]), copies > 0 {
            do {
                let text = try String(contentsOfFile: arguments[1], encoding: .utf8)
                try await benchmarkWrapping(text: String(repeating: text, count: copies))
            } catch {
                FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8))
                exit(1)
            }
            return
        }
        if arguments == ["--verify-edit-actions"] {
            do { try verifyEditActions(); print("Matched native selection and forward deletion, and verified guarded clipboard actions and undo.") }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-context-menu"] {
            do { try verifyContextMenu() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-edits"] {
            do { try verifyEdits(); print("Verified mounted Rust edit, undo, redo and source synchronization.") }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        #endif
        let rust = arguments.last == "--rust"
        if rust { arguments.removeLast() }
        let viewportOnly = arguments.first == "--measure-viewport"
        let measure = arguments.count == 3 && (arguments.first == "--measure" || viewportOnly)
        let copies = measure ? Int(arguments[2]) ?? 0 : 1
        guard (measure || arguments.count == 1 && !viewportOnly), copies > 0 else {
            let usage = """
                Usage: appkit-reference NEW_OUTPUT_FOLDER [--rust]
                   or: appkit-reference --measure UTF8_FILE COPIES [--rust]
                   or: appkit-reference --measure-viewport UTF8_FILE COPIES [--rust]
                   or: appkit-reference --measure-wrap UTF8_FILE COPIES

                """
            FileHandle.standardError.write(Data(usage.utf8))
            exit(2)
        }
        let target = URL(fileURLWithPath: arguments[measure ? 1 : 0])
        do {
            if measure {
                let text = try String(contentsOf: target, encoding: .utf8)
                try await benchmark(text: String(repeating: text, count: copies), rust: rust, viewportOnly: viewportOnly)
            } else {
                try capture(in: target, rust: rust)
            }
        } catch {
            let message = "Editor run failed for \(target.path): \(error.localizedDescription) Use a fresh output folder from a signed-in macOS desktop session.\n"
            FileHandle.standardError.write(Data(message.utf8))
            exit(1)
        }
    }

    @MainActor
    private static func mount(
        text: String, rust: Bool, window: @autoclosure () -> NSWindow? = nil, appearance: NSAppearance.Name = .aqua
    ) throws -> (NSWindow, Surface) {
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        let window = window() ?? NSWindow(
            contentRect: NSRect(x: 80, y: 80, width: 560, height: 220),
            styleMask: [.titled],
            backing: .buffered,
            defer: false
        )
        window.title = "Editor comparison"
        window.appearance = NSAppearance(named: appearance)
        let surface = try Surface.make(text: text, rust: rust)
        window.contentView = surface.container
        window.makeKeyAndOrderFront(nil)
        surface.container.layoutSubtreeIfNeeded()
        guard surface.editor.window === window,
              window.makeFirstResponder(surface.editor),
              window.firstResponder === surface.editor else {
            window.orderOut(nil)
            throw CaptureError.focus
        }
        return (window, surface)
    }

    @MainActor
    private static func sendKey(
        _ code: UInt16, _ characters: String, _ modifiers: NSEvent.ModifierFlags, to window: NSWindow,
        throughApplication: Bool = false
    ) throws {
        for kind in [NSEvent.EventType.keyDown, .keyUp] {
            guard let event = NSEvent.keyEvent(
                with: kind, location: .zero, modifierFlags: modifiers,
                timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
                context: nil, characters: characters, charactersIgnoringModifiers: characters,
                isARepeat: false, keyCode: code
            ) else { throw CaptureError.keyEvent }
            if throughApplication { NSApp.sendEvent(event) }
            else { window.sendEvent(event) }
        }
    }

</host:copy>

Record the result of each key. The fixture checks that text insertion,
selection, deletion and Return take effect before emitting evidence.

<host:copy id="editor-appkit-fixture">
    @MainActor
    private static func capture(in folder: URL, rust: Bool) throws {
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)

        let (window, surface) = try mount(text: "one café 😀\nsecond line\n", rust: rust)
        defer { window.orderOut(nil) }
        surface.placeCaret(3)

        var steps = [try record("initial", surface: surface, in: folder)]
        for (label, code, characters, modifiers) in [
            ("type-x", UInt16(7), "x", NSEvent.ModifierFlags()),
            ("option-left", 123, "\u{F702}", .option),
            ("shift-right", 124, "\u{F703}", .shift),
            ("backspace", 51, "\u{7F}", []),
            ("return", 36, "\r", []),
        ] {
            try sendKey(code, characters, modifiers, to: window)
            steps.append(try record(label, surface: surface, in: folder))
        }
        guard steps[1].text == "onex café 😀\nsecond line\n",
              steps[3].selectionUTF16[1] > 0,
              steps[4].text.utf16.count < steps[3].text.utf16.count,
              steps[5].text.utf16.count == steps[4].text.utf16.count + 1 else {
            throw CaptureError.keyboardReplay
        }

        let capture = Capture(
            macOS: ProcessInfo.processInfo.operatingSystemVersionString,
            backingScale: window.backingScaleFactor,
            viewSize: [surface.scroll.bounds.width, surface.scroll.bounds.height],
            steps: steps
        )
        let json = JSONEncoder()
        json.outputFormatting = [.prettyPrinted, .sortedKeys]
        try json.encode(capture).write(to: folder.appendingPathComponent("trace.json"), options: .atomic)
        print("Captured \(steps.count) \(rust ? "Rust SwiftUI" : "AppKit") editor states in \(folder.path)")
    }

</host:copy>

Replay Option-arrow and Shift-Option-arrow against NSTextView. Compare every
UTF-16 selection and confirm that navigation preserves the authored bytes.
The cases cross line endings, change direction inside a selection, and cross
multiple snapshot slices in both directions. A separate Up and Down sequence
checks that crossing a short row or hitting a document edge preserves the
reference's desired column. A lateral key must retire that column.

The pointer replay sends the same click counts through the mounted NSTextView
and Rust editor. Compare the caret, word selections and full authored rows.
The CRLF fixture also checks that selecting a paragraph leaves its original
bytes intact. Replays drag both ways and return into the original unit to
check that the anchor survives direction changes without selecting fragments.
Sample opposing sides of the comma, the following space, and the emoji.
Click near the start of the next authored row to check its selection stops
at the CRLF boundary.
Replay the same glyph-edge checks within a Hebrew row and within the
Hebrew run of a mixed-direction row. Pass `right-to-left` or
`mixed-direction` after the output directory to replay each case in a
fresh application process with an independent AppKit event queue.
The wrapped-shift replay starts with a selection and Shift-clicks inside
and beyond both ends. Its drags cross the fixed edge in both directions and
return into the original range. The fixture verifies that the sample
actually wraps before delivering events.
The wrapped replay also checks plain clicks and drags across visual rows.
Give NSTextView's synchronous tracking loop the original window-coordinate
events. AppKit's posted-event round trip can change synthetic coordinates,
turning a stationary click into a short drag on a scaled display.
The affinity replay clicks the trailing and leading ends of the same
wrap boundary. Compare the source offset and the caret rectangle's visual
row. Then send a vertical arrow to check that movement starts on that row.

<host:copy id="editor-appkit-word-witness">
    @MainActor
    private final class PointerReplayApplication: NSApplication {
        private var trackingEvents: ArraySlice<NSEvent> = []

        func track(_ events: [NSEvent], in view: NSView, down: NSEvent) throws {
            trackingEvents = events[...]
            defer { trackingEvents = [] }
            view.mouseDown(with: down)
            guard trackingEvents.isEmpty else { throw CaptureError.editBoundary("pointer tracking consumed all events") }
        }

        override func nextEvent(matching mask: NSEvent.EventTypeMask, until expiration: Date?,
                                inMode mode: RunLoop.Mode, dequeue: Bool) -> NSEvent? {
            if let event = trackingEvents.first, mask.contains(.init(rawValue: 1 << event.type.rawValue)) {
                if dequeue { trackingEvents.removeFirst() }
                return event
            }
            return super.nextEvent(matching: mask, until: expiration, inMode: mode, dequeue: dequeue)
        }
    }

    @MainActor
    private static func verifyPointerSelection(in folder: URL, scenario: String?) throws {
        guard let application = PointerReplayApplication.shared as? PointerReplayApplication else {
            throw CaptureError.editBoundary("pointer replay application")
        }
        typealias Gesture = (offset: Int, count: Int, drag: [Int], inset: CGFloat)
        let source = "café, alpha_beta don't 😀\r\nsecond line\nthird line\n"
        let wrappedSource = String(repeating: "word ", count: 36) + "end\nFollowing line."
        let basic: [(offset: Int, count: Int, drag: [Int])] = [
            (1, 1, []), (1, 2, []), (8, 2, []), (19, 2, []), (10, 3, []), (28, 3, []),
            (8, 2, [19]), (8, 2, [1]), (8, 2, [19, 1]), (8, 2, [1, 19]), (8, 2, [19, 10]), (8, 2, [29]),
            (29, 3, [42]), (29, 3, [8]), (29, 3, [42, 8]), (29, 3, [8, 42]), (29, 3, [42, 33]),
        ]
        let edges: [(offset: Int, inset: CGFloat)] = [(4, 1), (4, 6), (5, 1), (5, 6), (6, 1), (6, 6), (22, 1), (22, 6), (23, 1), (23, 15), (27, 1)]
        func doubleClicks(_ positions: [(Int, CGFloat)]) -> [Gesture] {
            positions.map { (offset: $0.0, count: 2, drag: [], inset: $0.1) }
        }
        let gestures: [Gesture] = basic.map { (offset: $0.offset, count: $0.count, drag: $0.drag, inset: 1) }
            + doubleClicks(edges)
        func prepare(_ surface: Surface, wrapped: Bool) {
            if let native = surface.editor as? NSTextView, let container = native.textContainer {
                if wrapped {
                    surface.scroll.hasHorizontalScroller = false
                    native.isHorizontallyResizable = false
                    container.widthTracksTextView = true
                }
                native.layoutManager?.ensureLayout(for: container)
            }
            #if HICKORY_RUST_HOST
            if wrapped, let editor = surface.editor as? RustEditorView { editor.wrapsSourceLines = true }
            #endif
        }
        func deliver(down: NSEvent, drags: [NSEvent], up: NSEvent, to view: NSView, rust: Bool) throws {
            // NSTextView pulls tracking events synchronously until mouse-up.
            if rust {
                view.mouseDown(with: down)
                for drag in drags { view.mouseDragged(with: drag) }
                view.mouseUp(with: up)
            } else {
                try application.track(drags + [up], in: view, down: down)
            }
        }
        func replay(source: String, gestures: [Gesture], rust: Bool,
                    wrapped: Bool, extending initial: NSRange?) throws -> [[Int]] {
            let (window, surface) = try mount(text: source, rust: rust)
            defer { window.orderOut(nil) }
            prepare(surface, wrapped: wrapped)
            guard let input = surface.editor as? NSTextInputClient else { throw CaptureError.focus }
            if wrapped {
                let first = input.firstRect(forCharacterRange: NSRange(location: 5, length: 0), actualRange: nil)
                let continuation = input.firstRect(forCharacterRange: NSRange(location: 110, length: 0), actualRange: nil)
                guard first.height > 0, continuation.height > 0, first.midY > continuation.midY else {
                    throw CaptureError.editBoundary("pointer fixture spans visual rows (Rust=\(rust), \(first), \(continuation))")
                }
            }
            return try gestures.map { gesture in
                surface.placeCaret(0)
                if let initial {
                    (surface.editor as? NSTextView)?.setSelectedRange(initial)
                    #if HICKORY_RUST_HOST
                    _ = (surface.editor as? RustEditorView)?.setSelection(initial)
                    #endif
                }
                let began = ProcessInfo.processInfo.systemUptime
                @MainActor func event(_ type: NSEvent.EventType, offset: Int, number: Int) throws -> NSEvent {
                    let rect = input.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
                    let point = window.convertPoint(fromScreen: NSPoint(x: rect.minX + gesture.inset, y: rect.midY))
                    guard let event = NSEvent.mouseEvent(
                        with: type, location: point, modifierFlags: initial == nil ? [] : .shift,
                        timestamp: began + Double(number) * 0.1, windowNumber: window.windowNumber,
                        context: nil, eventNumber: number, clickCount: gesture.count, pressure: type == .leftMouseUp ? 0 : 1
                    ) else { throw CaptureError.editBoundary("pointer event creation") }
                    return event
                }
                let down = try event(.leftMouseDown, offset: gesture.offset, number: 0)
                let drags = try gesture.drag.enumerated().map { number, offset in
                    try event(.leftMouseDragged, offset: offset, number: number + 1)
                }
                let up = try event(.leftMouseUp, offset: gesture.drag.last ?? gesture.offset, number: drags.count + 1)
                try deliver(down: down, drags: drags, up: up, to: surface.editor, rust: rust)
                let (text, selection) = surface.readState()
                guard text.utf8.elementsEqual(source.utf8) else { throw CaptureError.editBoundary("pointer changed source") }
                return [selection.location, selection.length]
            }
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        func compare(_ label: String, source: String, gestures: [Gesture], recorded: [[Int]]? = nil,
                     wrapped: Bool = false, extending initial: NSRange? = nil) throws {
            let native = try replay(source: source, gestures: gestures, rust: false, wrapped: wrapped, extending: initial)
            let rust = try replay(source: source, gestures: gestures, rust: true, wrapped: wrapped, extending: initial)
            try encoder.encode(["native": native, "rust": rust]).write(to: folder.appendingPathComponent("\(label).json"))
            for (step, expected) in native.enumerated() where rust[step] != expected {
                throw CaptureError.editBoundary("\(label) gesture \(step + 1): expected \(expected), got \(rust[step])")
            }
            if let recorded, native != recorded { throw CaptureError.editBoundary("\(label) recorded native ranges") }
            print("Matched \(native.count) AppKit selections for \(label).")
        }
        func verifyWrapAffinity(rust: Bool) throws {
            let (window, surface) = try mount(text: wrappedSource, rust: rust)
            defer { window.orderOut(nil) }
            prepare(surface, wrapped: true)
            guard let input = surface.editor as? NSTextInputClient else { throw CaptureError.focus }
            func caretRect(_ offset: Int) -> NSRect {
                input.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
            }
            surface.placeCaret(0)
            let first = caretRect(0)
            guard let seam = (1..<wrappedSource.utf16.count).first(where: { caretRect($0).midY < first.midY }),
                  first.height > 0 else { throw CaptureError.editBoundary("wrapped caret fixture") }
            let second = caretRect(seam)
            let right = window.convertPoint(toScreen: NSPoint(x: surface.container.bounds.maxX - 10, y: 0)).x
            for (point, expectedRow, movesDown) in [
                (NSPoint(x: right, y: first.midY), first, true),
                (NSPoint(x: second.minX + 1, y: second.midY), second, false),
            ] {
                let position = window.convertPoint(fromScreen: point)
                let began = ProcessInfo.processInfo.systemUptime
                func event(_ type: NSEvent.EventType) throws -> NSEvent {
                    guard let event = NSEvent.mouseEvent(
                        with: type, location: position, modifierFlags: [], timestamp: began,
                        windowNumber: window.windowNumber, context: nil, eventNumber: 0,
                        clickCount: 1, pressure: type == .leftMouseUp ? 0 : 1
                    ) else { throw CaptureError.editBoundary("wrapped caret pointer event") }
                    return event
                }
                let down = try event(.leftMouseDown), up = try event(.leftMouseUp)
                try deliver(down: down, drags: [], up: up, to: surface.editor, rust: rust)
                let selected = surface.selection()
                let rect = caretRect(selected.location)
                let onExpectedSide = movesDown ? rect.minX > point.x - 64 : abs(rect.minX - expectedRow.minX) < 1
                guard selected == NSRange(location: seam, length: 0), abs(rect.midY - expectedRow.midY) < 1,
                      onExpectedSide else {
                    throw CaptureError.editBoundary("wrap caret affinity (Rust=\(rust), expected offset \(seam) on row \(expectedRow.midY), got \(selected) on row \(rect.midY))")
                }
                try sendKey(movesDown ? 125 : 126, movesDown ? "\u{F701}" : "\u{F700}", [], to: window)
                let moved = surface.selection()
                let destination = movesDown ? second : first
                guard moved.length == 0, moved != selected, abs(caretRect(moved.location).midY - destination.midY) < 1,
                      surface.readState().0.utf8.elementsEqual(wrappedSource.utf8) else {
                    throw CaptureError.editBoundary("vertical movement from wrapped caret (Rust=\(rust), got \(moved))")
                }
            }
        }
        switch scenario {
        case nil:
            try compare("pointer-selections", source: source, gestures: gestures, recorded: [
            [1, 0], [0, 4], [6, 10], [17, 5], [0, 27], [27, 12],
            [6, 16], [0, 16], [0, 16], [6, 16], [6, 10], [6, 27],
            [27, 23], [0, 39], [0, 39], [27, 23], [27, 12],
            [4, 1], [4, 1], [5, 1], [5, 1], [6, 10], [6, 10], [22, 1], [22, 1], [23, 2], [23, 2], [27, 6],
            ])
        case "right-to-left":
            try compare("right-to-left", source: "שלום עולם, בדיקה\n",
                    gestures: doubleClicks([(3, -6), (4, -1), (4, 1), (4, 6), (4, -6), (9, -1), (9, 1), (9, -6), (10, 1), (11, -1)]),
                    recorded: [[0, 4], [4, 1], [0, 4], [0, 4], [4, 1], [9, 1], [5, 4], [9, 1], [9, 1], [11, 5]])
        case "mixed-direction":
            try compare("mixed-direction", source: "left שלום עולם, right\n",
                    gestures: doubleClicks([(8, -6), (9, -1), (9, 1), (9, 6), (9, -6), (10, -1), (10, 1), (10, 6), (11, -1), (11, 1)]),
                    recorded: [[5, 4], [9, 1], [5, 4], [5, 4], [9, 1], [10, 4], [9, 1], [9, 1], [10, 4], [10, 4]])
        case "wrapped":
            let clicks: [Gesture] = [(110, 1, [], 1), (111, 1, [], 1), (112, 1, [], 1), (112, 1, [], 4),
                (117, 1, [], 1), (137, 1, [], 1), (8, 1, [112], 1), (137, 1, [12], 1),
                (72, 2, [133], 1), (137, 2, [12], 1), (77, 3, [], 1)]
            try compare("wrapped-pointer", source: wrappedSource, gestures: clicks, recorded: [
                [110, 0], [111, 0], [112, 0], [112, 0], [117, 0], [137, 0],
                [8, 104], [12, 125], [70, 64], [10, 129], [0, 184],
            ], wrapped: true)
        case "wrapped-affinity":
            try verifyWrapAffinity(rust: false)
            try verifyWrapAffinity(rust: true)
            print("Kept the caret on either visual row at a shared wrap boundary.")
        case "wrapped-shift":
            let extensionClicks: [Gesture] = [(12, 1, [], 1), (137, 1, [], 1), (75, 1, [], 1),
                (105, 1, [], 1), (92, 1, [], 1), (93, 1, [], 1),
                (12, 1, [8], 1), (12, 1, [60], 1), (12, 1, [90], 1), (12, 1, [132], 1),
                (12, 1, [132, 90], 1), (75, 1, [40], 1), (75, 1, [90], 1), (75, 1, [132], 1),
                (105, 1, [17], 1), (105, 1, [90], 1), (105, 1, [132], 1),
                (138, 1, [17], 1), (138, 1, [90], 1), (138, 1, [145], 1)]
            try compare("wrapped-shift-pointer", source: wrappedSource, gestures: extensionClicks,
                        wrapped: true, extending: NSRange(location: 70, length: 45))
        default:
            throw CaptureError.editBoundary("unknown pointer replay scenario")
        }
    }

    @MainActor
    private static func verifyNavigation(in folder: URL, vertical: Bool) throws {
        let sample = "café,  alpha_beta don't two-words 😀\n   èlan.\r\n\nZ"
        let wide = "first" + String(repeating: " ", count: 12_288) + "last"
        let longWord = String(repeating: "a", count: 12_288)
        let uneven = "0123456789\r\nx\r\nabcdef\r\n\r\nlast long line\r\n"
        let cases: [(source: String, start: Int, moves: [String])] = vertical ? [
            (uneven, 7, Array(repeating: "down", count: 6) + Array(repeating: "up", count: 6)),
            (uneven, 7, ["extend-down", "extend-down", "extend-up", "extend-up", "extend-up", "extend-down", "extend-down"]),
            (uneven, 7, ["down", "left", "down", "up", "up"]),
            ("0123\n🐝\nabcdef\n", 4, ["down", "down", "up", "up"]),
        ] : [
            (sample, 0, Array(repeating: "right", count: 8) + Array(repeating: "left", count: 8)),
            (sample, 2, ["extend-right", "extend-left", "extend-left", "extend-right", "extend-right", "left"]),
            (sample, 44, ["extend-left", "extend-left", "extend-right", "extend-right", "right"]),
            (wide, 5, ["right", "left", "left", "extend-right", "extend-right"]),
            (longWord, 6000, ["right", "left", "extend-right", "extend-left"]),
        ]
        func replay(_ scenario: (source: String, start: Int, moves: [String]), rust: Bool) throws -> [[Int]] {
            let (window, surface) = try mount(text: scenario.source, rust: rust)
            defer { window.orderOut(nil) }
            surface.placeCaret(scenario.start)
            if vertical, let textView = surface.editor as? NSTextView, let container = textView.textContainer {
                // Up and Down depend on laid-out glyphs even in a synchronous replay.
                textView.layoutManager?.ensureLayout(for: container)
            }
            return try scenario.moves.map { move in
                let arrow = move.split(separator: "-").last
                let key: (UInt16, String)
                switch arrow {
                case "left": key = (123, "\u{F702}")
                case "right": key = (124, "\u{F703}")
                case "up": key = (126, "\u{F700}")
                case "down": key = (125, "\u{F701}")
                default: throw CaptureError.keyboardReplay
                }
                var flags: NSEvent.ModifierFlags = vertical ? [] : .option
                if move.hasPrefix("extend") { flags.insert(.shift) }
                try sendKey(key.0, key.1, flags, to: window)
                let (text, selection) = surface.readState()
                guard text.utf8.elementsEqual(scenario.source.utf8) else {
                    throw CaptureError.editBoundary("navigation changed source")
                }
                return [selection.location, selection.length]
            }
        }
        var observations: [[String: [[Int]]]] = []
        for (index, scenario) in cases.enumerated() {
            let native = try replay(scenario, rust: false)
            let rust = try replay(scenario, rust: true)
            for (step, expected) in native.enumerated() where rust[step] != expected {
                throw CaptureError.editBoundary("navigation scenario \(index + 1), step \(step + 1) (\(scenario.moves[step])): expected \(expected), got \(rust[step])")
            }
            observations.append(["native": native, "rust": rust])
        }
        let firstMove = vertical ? [13, 0] : [4, 0]
        guard observations.first?["native"]?.first == firstMove else {
            throw CaptureError.keyboardReplay
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        let name = vertical ? "vertical" : "word"
        try encoder.encode(observations).write(to: folder.appendingPathComponent("\(name)-selections.json"))
        print("Matched AppKit selections after \(cases.reduce(0) { $0 + $1.moves.count }) \(name) movement keys.")
    }
</host:copy>

Measure mount through the first viewport bitmap with the UTF-8 input already
in memory. Then jump to 24 positions and measure viewport rendering after
each jump and after a real typing event. Backspace restores the insertion
between samples. The driver reads the selection without exporting the full
document on the timed path. Measurements include bitmap rendering and exclude
PNG encoding, Hickory parsing and rich projections.

Measure clip panning through an AppKit bitmap when the document exceeds
the viewport. Move on the vertical axis when available and use the horizontal
axis for a single unwrapped row. A pan must move the clip without moving the
source caret. Alternate window widths for every workload and keep the
individual samples for comparing variation between runs.
Write the phase to standard error before starting each timed operation.
Flush completed phase timings directly to standard output so a process
stopped by the runner leaves a partial measurement. The last phase marks
whether the exact byte and selection checks completed.

For wrapping, run the same replay on the demo's authored lines and on short
and long single-line prose and code fixtures. Give the synthetic cases explicit
prose and code ranges, including after a source edit. Their first bitmap can
show the horizontal fallback while wrap measurement runs in the background.
Record the first render and the render after wrapped rows reach the view for
the current source and viewport width. For each synthetic fixture, wait for the
backspace to settle before starting the next sample, so a new edit cannot cancel
the preceding layout and hide its latency. Check the selection in source
coordinates after resizing and exact UTF-8 recovery after the replay.
The startup fixture begins with two long authored lines in the viewport.
Measure the first wrapped paint, then seek into the following line and check
that its layout still arrives with the exact source and caret.
The resize fixture alternates two widths while the caret sits near the end
of an oversized code line. Check the source hit at that caret on each
settled layout. The first visit to a second width must retain the first
layout's lexical index. A same-length edit must retire that index.
Report the cost of returning to a measured width. Write each timing as soon as
its render and checks finish so an interrupted run retains its completed work.
Keep the existing end-of-batch summaries for complete runs.
Use `--measure-viewport UTF8_FILE COPIES [--rust]` to measure pan and
resize from the initial viewport when a seek or edit blocks the full
replay. The two modes exercise different starting positions. Compare
stock and Rust within the same mode and retain the exact-source check.

<host:copy id="editor-appkit-workload">
    private enum BenchmarkWrapping: String {
        case authoredLines = "wrapped authored lines"
        case prose = "single prose paragraph"
        case code = "single code line"
    }

    #if HICKORY_RUST_HOST
    @MainActor
    private static func benchmarkWrapping(text: String) async throws {
        try await benchmark(text: text, rust: true, wrapping: .authoredLines)
        for repeats in [128, 2048] {
            let prose = String(repeating: "A narrow window can balance café and wind. ", count: repeats) + "End."
            try await benchmark(text: prose, rust: true, wrapping: .prose)
            let code = "render(" + String(repeating: "entry.withTitle(\"café\").withWidth(120), ", count: repeats) + "last);"
            try await benchmark(text: code, rust: true, wrapping: .code)
        }
    }

    @MainActor
    private static func configureWrapping(_ policy: BenchmarkWrapping, surface: Surface) throws {
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        if policy != .authoredLines {
            let prose = policy == .prose ? [0..<1] : []
            let code = policy == .code ? IndexSet(integer: 0) : IndexSet()
            let present: (RustEditorSnapshot) -> Bool = { [weak editor] source in
                editor?.present(source: source, blocks: [], styles: [], codeLines: code, proseParagraphs: prose) == true
            }
            guard present(editor.document.snapshot()) else { throw CaptureError.editBoundary("wrap benchmark projection") }
            editor.didEdit = { source, _ in _ = present(source) }
        }
        editor.wrapsSourceLines = true
    }

    @MainActor
    private static func renderSettledSingleLine(_ surface: Surface, line: Int = 0) async throws {
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let deadline = ContinuousClock.now + .seconds(10)
        while ContinuousClock.now < deadline {
            if editor.hasInstalledWrap(forSourceLine: line) {
                _ = try render(surface)
                return
            }
            try await Task.sleep(for: .milliseconds(1))
        }
        throw CaptureError.editBoundary("render settled wrap geometry for the single-line fixture")
    }

    @MainActor
    private static func benchmarkWrapStart() async throws {
        let leading = String(repeating: "alpha beta café 🐝 ", count: 600) + "\r\n"
        let following = String(repeating: "zeta eta compound café 🐝 ", count: 8_000)
        let text = leading + following
        let trailingCaret = NSRange(location: text.utf16.count, length: 0)
        var firstRow: [Double] = []
        for _ in 0..<5 {
            let (window, surface) = try mount(text: text, rust: true)
            defer { window.orderOut(nil) }
            let start = ProcessInfo.processInfo.systemUptime
            try configureWrapping(.authoredLines, surface: surface)
            try await renderSettledSingleLine(surface)
            firstRow.append((ProcessInfo.processInfo.systemUptime - start) * 1000)

            surface.placeCaret(trailingCaret.location)
            try await renderSettledSingleLine(surface, line: 1)
            guard surface.selection() == trailingCaret, surface.readState().0.utf8.elementsEqual(text.utf8) else {
                throw CaptureError.editBoundary("long wrap startup and trailing caret")
            }
        }
        print("AppKit time to display the first wrapped line with \(following.utf16.count) UTF-16 units on the next line")
        let samples = firstRow.map { String(format: "%.2f", $0) }.joined(separator: ", ")
        let median = String(format: "%.2f", firstRow.sorted()[firstRow.count / 2])
        print("Five samples in ms: \(samples)")
        print("Median \(median) ms")
    }

    @MainActor
    private static func benchmarkWrapResize() async throws {
        let text = String(repeating: "render(entry.withTitle(\"café 🐝\"), next); ", count: 16_000) + "last);"
        let caret = NSRange(location: text.utf16.count - 4, length: 0)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        try configureWrapping(.code, surface: surface)
        surface.placeCaret(caret.location)
        let widths: [CGFloat] = [530, 350]
        var times: [Double] = []
        var retainedIndex: AnyObject?
        for _ in 0..<4 {
            for width in widths {
                let start = ProcessInfo.processInfo.systemUptime
                window.setContentSize(NSSize(width: width, height: 220))
                surface.container.layoutSubtreeIfNeeded()
                try await renderSettledSingleLine(surface)
                times.append((ProcessInfo.processInfo.systemUptime - start) * 1_000)
                guard let indexed = editor.cachedLargeCodeWrapIndex,
                      retainedIndex.map({ $0 === indexed }) ?? true else {
                    throw CaptureError.editBoundary("oversized code reflow retains its lexical index")
                }
                retainedIndex = indexed
                let rect = editor.firstRect(forCharacterRange: caret, actualRange: nil)
                let viewport = window.convertToScreen(editor.convert(editor.visibleRect, to: nil))
                guard surface.selection() == caret, rect.intersects(viewport),
                      editor.characterIndex(for: NSPoint(x: rect.minX + 0.25, y: rect.midY)) == caret.location else {
                    throw CaptureError.editBoundary("oversized code reflow and caret geometry")
                }
            }
        }
        guard surface.readState().0.utf8.elementsEqual(text.utf8) else {
            throw CaptureError.editBoundary("oversized code reflow source bytes")
        }
        let edit = caret.location..<(caret.location + 1)
        let expected = (text as NSString).replacingCharacters(in: NSRange(location: edit.lowerBound, length: 1), with: ",")
        guard editor.replace(edit, in: editor.document.snapshot(), with: ",", selection: caret),
              editor.cachedLargeCodeWrapIndex == nil else {
            throw CaptureError.editBoundary("an equal-length code edit retires the old lexical index")
        }
        try await renderSettledSingleLine(surface)
        guard let rebuilt = editor.cachedLargeCodeWrapIndex, rebuilt !== retainedIndex,
              surface.selection() == caret, surface.readState().0.utf8.elementsEqual(expected.utf8) else {
            throw CaptureError.editBoundary("edited oversized code installs a new lexical index")
        }
        let warm = times.dropFirst(widths.count).sorted()
        let samples = times.map { String(format: "%.2f", $0) }.joined(separator: ", ")
        let median = String(format: "%.2f", (warm[2] + warm[3]) / 2)
        print("AppKit settled resize for a \(text.utf16.count)-unit code line")
        print("Eight samples in ms: \(samples)")
        print("Median when returning to a width: \(median) ms")
    }
    #endif

    @MainActor
    private static func benchmark(
        text: String, rust: Bool, wrapping: BenchmarkWrapping? = nil, viewportOnly: Bool = false
    ) async throws {
        // Write progress outside the measured operations so a terminated run
        // preserves the last phase and any finished samples in redirected logs.
        func stage(_ name: String) {
            FileHandle.standardError.write(Data("benchmark: \(name)\n".utf8))
        }
        func result(_ line: String) {
            FileHandle.standardOutput.write(Data("\(line)\n".utf8))
        }
        func ms(_ time: Double) -> String { String(format: "%.2f ms", time * 1000) }
        func record(_ operation: String, _ index: Int, _ elapsed: Double, into times: inout [Double]) {
            times.append(elapsed)
            result("\(operation) sample \(index): \(ms(elapsed))")
        }
        func report(_ operation: String, _ times: [Double]) {
            guard !times.isEmpty else { return }
            let p95 = times.sorted()[Int(ceil(0.95 * Double(times.count))) - 1]
            result("\(operation) and render p95 \(ms(p95))")
            result("\(operation) samples: \(times.map(ms).joined(separator: ", "))")
        }
        let samples = 24
        result("\(wrapping?.rawValue ?? (rust ? "Rust SwiftUI" : "AppKit")), \(text.utf8.count) bytes, \(samples) samples")
        let original = text as NSString
        stage("mount and first viewport")
        let start = ProcessInfo.processInfo.systemUptime
        let (window, surface) = try mount(text: text, rust: rust)
        defer { window.orderOut(nil) }
        #if HICKORY_RUST_HOST
        if let wrapping { try configureWrapping(wrapping, surface: surface) }
        #endif
        _ = try render(surface)
        let open = ProcessInfo.processInfo.systemUptime - start
        result("mount and render \(ms(open))")
        #if HICKORY_RUST_HOST
        let measuresSingleLine = wrapping == .prose || wrapping == .code
        if measuresSingleLine {
            let settle = ProcessInfo.processInfo.systemUptime
            try await renderSettledSingleLine(surface)
            let settledWrap = open + (ProcessInfo.processInfo.systemUptime - settle)
            result("mount and settled wrap render \(ms(settledWrap))")
        }
        #endif

        var jumps: [Double] = []
        var edits: [Double] = []
        var settledEdits: [Double] = []
        let editSamples = viewportOnly ? 0 : samples
        for sample in 0..<editSamples {
            let index = sample + 1
            let (offset, edit, editTime) = try autoreleasepool {
                var offset = original.length / samples * index
                if offset < original.length {
                    offset = original.rangeOfComposedCharacterSequence(at: offset).location
                }
                stage("seek \(index)/\(samples)")
                let jump = ProcessInfo.processInfo.systemUptime
                surface.placeCaret(offset)
                _ = try render(surface)
                record("jump", index, ProcessInfo.processInfo.systemUptime - jump, into: &jumps)

                stage("insert \(index)/\(samples)")
                let edit = ProcessInfo.processInfo.systemUptime
                try sendKey(7, "x", [], to: window)
                _ = try render(surface)
                let editTime = ProcessInfo.processInfo.systemUptime - edit
                guard surface.selection() == NSRange(location: offset + 1, length: 0) else {
                    throw CaptureError.benchmarkReplay
                }
                return (offset, edit, editTime)
            }
            #if HICKORY_RUST_HOST
            if measuresSingleLine {
                try await renderSettledSingleLine(surface)
                record("insert and settled wrap", index, ProcessInfo.processInfo.systemUptime - edit, into: &settledEdits)
            }
            #endif
            record("insert", index, editTime, into: &edits)
            try autoreleasepool {
                try sendKey(51, "\u{7F}", [], to: window)
                guard surface.selection() == NSRange(location: offset, length: 0) else {
                    throw CaptureError.benchmarkReplay
                }
            }
            #if HICKORY_RUST_HOST
            if measuresSingleLine { try await renderSettledSingleLine(surface) }
            #endif
        }
        report("jump", jumps)
        report("insert", edits)
        report("insert and settled wrap", settledEdits)

        let selection = surface.selection()
        let clip = surface.scroll.contentView
        let viewport = clip.bounds
        let document = clip.documentRect
        let verticalPan = document.height > viewport.height
        if verticalPan || document.width > viewport.width {
            let current = verticalPan ? viewport.minY : viewport.minX
            let lower = verticalPan ? document.minY : document.minX
            let page = verticalPan ? viewport.height : viewport.width
            let upper = (verticalPan ? document.maxY : document.maxX) - page
            let destination = current > lower ? max(lower, current - page / 2) : min(upper, current + page / 2)
            var alternate = viewport.origin
            if verticalPan { alternate.y = destination } else { alternate.x = destination }
            let operation = verticalPan ? "vertical clip pan" : "horizontal clip pan"
            var pans: [Double] = []
            for sample in 0..<samples {
                stage("pan \(sample + 1)/\(samples)")
                let start = ProcessInfo.processInfo.systemUptime
                try autoreleasepool {
                    let before = clip.bounds.origin
                    clip.scroll(to: sample.isMultiple(of: 2) ? alternate : viewport.origin)
                    surface.scroll.reflectScrolledClipView(clip)
                    _ = try render(surface)
                    let elapsed = ProcessInfo.processInfo.systemUptime - start
                    guard clip.bounds.origin != before, surface.selection() == selection else {
                        throw CaptureError.editBoundary("benchmark clip pan and selection")
                    }
                    record(operation, sample + 1, elapsed, into: &pans)
                }
            }
            report(operation, pans)
        }

        var resizes: [Double] = []
        var settledResizes: [Double] = []
        let widths: [CGFloat] = [320, 480, 720, 560]
        for sample in 0..<samples {
            stage("resize \(sample + 1)/\(samples)")
            let start = ProcessInfo.processInfo.systemUptime
            let elapsed = try autoreleasepool {
                let target = NSSize(width: widths[sample % widths.count], height: 220)
                window.setContentSize(target)
                surface.container.layoutSubtreeIfNeeded()
                _ = try render(surface)
                let elapsed = ProcessInfo.processInfo.systemUptime - start
                guard window.contentView?.bounds.size == target, surface.selection() == selection else {
                    throw CaptureError.editBoundary("benchmark resize and selection")
                }
                return elapsed
            }
            #if HICKORY_RUST_HOST
            if measuresSingleLine {
                try await renderSettledSingleLine(surface)
                let settled = ProcessInfo.processInfo.systemUptime - start
                guard surface.selection() == selection else { throw CaptureError.benchmarkReplay }
                record("resize and settled wrap", sample + 1, settled, into: &settledResizes)
            }
            #endif
            record("resize", sample + 1, elapsed, into: &resizes)
        }
        report("resize", resizes)
        report("resize and settled wrap", settledResizes)
        stage("verify exact source")
        guard surface.readState().0.utf8.elementsEqual(text.utf8) else {
            throw CaptureError.editBoundary("benchmark source byte recovery")
        }
        stage("verified exact source")
    }

</host:copy>

The embedding app can refuse edits when a source revision has been superseded
or editing permission has changed. Verify that a refusal leaves source and
selection intact. Exercise undo through the window's undo manager and verify
that synchronizing a new workspace revision retires old edit history.

<host:copy id="editor-appkit-edit-boundary">
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor fileprivate static func verifyEdits() throws {
        let text = "🐝\r\nalpha\n"
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView,
              let history = editor.undoManager else { throw CaptureError.focus }
        history.groupsByEvent = false
        history.removeAllActions()
        var allowed = false
        var changes: [(String, NSRange)] = []
        editor.permitsEdit = { allowed }
        editor.didEdit = { snapshot, selection in
            changes.append((snapshot.string(in: 0..<snapshot.length) ?? "", selection))
        }
        editor.setCaret(2)
        let initialSelection = editor.sourceSelection
        editor.deleteBackward(nil)
        let base = editor.document.snapshot()
        guard changes.isEmpty, surface.readState().0 == text, editor.sourceSelection == initialSelection else {
            throw CaptureError.editBoundary("read-only deletion")
        }
        allowed = true
        history.beginUndoGrouping()
        let edited = editor.replace(4..<9, in: base, with: "bêta")
        history.endUndoGrouping()
        guard edited, !editor.replace(4..<9, in: base, with: "stale"), changes.count == 1,
              changes[0].0 == "🐝\r\nbêta\n", changes[0].1 == NSRange(location: 8, length: 0),
              history.canUndo else { throw CaptureError.editBoundary("revision and edit notification") }
        history.undo()
        guard changes.count == 2, surface.readState().0 == text, editor.sourceSelection == initialSelection,
              history.canRedo else {
            throw CaptureError.editBoundary("undo (\(changes.count) edit events, selection \(editor.sourceSelection), redo available \(history.canRedo))")
        }
        history.redo()
        guard changes.count == 3, surface.readState().0 == "🐝\r\nbêta\n",
              editor.sourceSelection == NSRange(location: 8, length: 0) else { throw CaptureError.editBoundary("redo") }
        editor.synchronize(source: "🐶\n", selection: NSRange(location: 1, length: 0))
        guard changes.count == 3, surface.readState().0 == "🐶\n", !history.canUndo,
              !history.canRedo, editor.sourceSelection == NSRange(location: 0, length: 0) else {
            throw CaptureError.editBoundary("external synchronization")
        }
    }
}
#endif
</host:copy>

Send the forward-delete key through AppKit and compare the resulting source and
selection with a mounted NSTextView. Route the clipboard selectors through the
Rust view's responder chain and use a private pasteboard. Check that read-only
copy works, a refused cut leaves the clipboard alone, and undo restores the
selected source after cutting.
Compare contextual menu requests inside and outside the current selection
with the stock text view. Dispatch the menu actions with a private clipboard
to verify permission changes and exact Undo without using the user's clipboard.
A separate drop witness supplies private AppKit dragging information to both
mounted views. Compare the selected insertion and Undo, then change the
Rust source or revoke permission between hover and drop to verify refusal.
On a replica, one move emits one Yrs update. Reuse the mounted drop
callbacks to verify that Undo and Redo retain the peer's contribution and
that a newly arrived peer update invalidates an earlier drop preview.

<host:copy id="editor-appkit-edit-actions-witness">
#if HICKORY_RUST_HOST
@MainActor private final class TextDropWitness: NSObject, NSDraggingInfo {
    let draggingDestinationWindow: NSWindow?
    var draggingSourceOperationMask: NSDragOperation = .copy
    var draggingLocation: NSPoint
    let draggingPasteboard: NSPasteboard
    var draggingSource: Any?
    let draggingSequenceNumber = 1
    let draggedImageLocation = NSPoint.zero
    let draggedImage: NSImage? = nil
    var draggingFormation: NSDraggingFormation = .none
    var animatesToDestination = false
    var numberOfValidItemsForDrop = 1
    let springLoadingHighlight: NSSpringLoadingHighlight = .none

    init(window: NSWindow, location: NSPoint, board: NSPasteboard) {
        draggingDestinationWindow = window
        draggingLocation = location
        draggingPasteboard = board
    }

    func slideDraggedImage(to screenPoint: NSPoint) {}
    func enumerateDraggingItems(options: NSDraggingItemEnumerationOptions, for view: NSView?, classes: [AnyClass],
                                searchOptions: [NSPasteboard.ReadingOptionKey: Any],
                                using block: (NSDraggingItem, Int, UnsafeMutablePointer<ObjCBool>) -> Void) {}
    func resetSpringLoading() {}

    static func stageMove(in editor: RustEditorView, range: NSRange, offset: Int, board: NSPasteboard) throws -> TextDropWitness {
        guard let window = editor.window, editor.setSelection(range), let item = editor.stageSelectedTextDrag() else {
            throw CaptureError.editBoundary("stage replica move")
        }
        board.clearContents()
        guard board.writeObjects([item]) else { throw CaptureError.editBoundary("publish replica drag board") }
        let rect = editor.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
        let point = window.convertPoint(fromScreen: NSPoint(x: rect.minX + 1, y: rect.midY))
        let sender = TextDropWitness(window: window, location: point, board: board)
        sender.draggingSource = editor
        sender.draggingSourceOperationMask = [.copy, .move]
        guard editor.draggingEntered(sender) == .move, editor.prepareForDragOperation(sender) else {
            throw CaptureError.editBoundary("admit replica drag preview")
        }
        return sender
    }
}

extension AppKitReference {
    @MainActor fileprivate static func verifyTextDrop() throws {
        let source = "café first\r\nsecond line\n"
        let insertion = "改🐝\r\n"
        let initial = NSRange(location: 0, length: 4)
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        guard board.setString(insertion, forType: .string) else { throw CaptureError.editBoundary("private drop board") }
        func drag(_ surface: Surface, window: NSWindow, offset: Int) throws -> TextDropWitness {
            guard let input = surface.editor as? NSTextInputClient else { throw CaptureError.focus }
            let rect = input.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
            let location = window.convertPoint(fromScreen: NSPoint(x: rect.minX + 1, y: rect.midY))
            return TextDropWitness(window: window, location: location, board: board)
        }
        for rust in [false, true] {
            let (window, surface) = try mount(text: source, rust: rust)
            defer { window.orderOut(nil) }
            if let field = surface.editor as? NSTextView {
                field.allowsUndo = true
                guard let container = field.textContainer else { throw CaptureError.focus }
                field.layoutManager?.ensureLayout(for: container)
            }
            guard let history = surface.editor.undoManager else { throw CaptureError.focus }
            history.groupsByEvent = false
            for offset in [8, 2] {
                if let field = surface.editor as? NSTextView { field.setSelectedRange(initial) }
                if let editor = surface.editor as? RustEditorView { _ = editor.setSelection(initial) }
                let sender = try drag(surface, window: window, offset: offset)
                guard surface.editor.draggingEntered(sender) == .copy, surface.editor.draggingUpdated(sender) == .copy,
                      surface.editor.prepareForDragOperation(sender), surface.selection() == initial,
                      surface.readState().0.utf8.elementsEqual(source.utf8) else { throw CaptureError.editBoundary("drop hover") }
                history.beginUndoGrouping()
                let accepted = surface.editor.performDragOperation(sender)
                history.endUndoGrouping()
                surface.editor.concludeDragOperation(sender)
                let expected = (source as NSString).replacingCharacters(in: NSRange(location: offset, length: 0), with: insertion)
                guard accepted, surface.readState().0.utf8.elementsEqual(expected.utf8),
                      surface.selection() == NSRange(location: offset, length: insertion.utf16.count)
                else { throw CaptureError.editBoundary("native text drop bytes and selection") }
                history.undo()
                guard surface.readState().0.utf8.elementsEqual(source.utf8),
                      surface.selection() == NSRange(location: offset, length: 0)
                else { throw CaptureError.editBoundary("native drop Undo") }
            }
        }
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let sender = try drag(surface, window: window, offset: 8)
        guard editor.draggingEntered(sender) == .copy, editor.prepareForDragOperation(sender) else {
            throw CaptureError.editBoundary("drop authority fixture")
        }
        let location = sender.draggingLocation
        sender.draggingLocation = NSPoint(x: -100, y: -100)
        guard editor.draggingUpdated(sender).isEmpty else { throw CaptureError.editBoundary("offscreen drop hover") }
        sender.draggingLocation = location
        guard editor.draggingUpdated(sender) == .copy else { throw CaptureError.editBoundary("return to text during one drag") }
        editor.permitsEdit = { false }
        guard !editor.performDragOperation(sender), editor.document.snapshot().matchesText(source) else {
            throw CaptureError.editBoundary("revoked drop permission")
        }
        editor.permitsEdit = { true }
        guard editor.draggingEntered(sender) == .copy, editor.prepareForDragOperation(sender) else {
            throw CaptureError.editBoundary("stale drop fixture")
        }
        editor.synchronize(source: "!" + source, selection: initial)
        guard !editor.performDragOperation(sender), editor.document.snapshot().matchesText("!" + source) else {
            throw CaptureError.editBoundary("obsolete drop revision")
        }
        sender.draggingSourceOperationMask = .move
        guard editor.draggingEntered(sender).isEmpty, !editor.prepareForDragOperation(sender) else {
            throw CaptureError.editBoundary("unsupported move-only drop")
        }
        editor.synchronize(source: source, selection: initial)
        guard let history = editor.undoManager else { throw CaptureError.focus }
        for (range, offset) in [(0..<4, 8), (5..<10, 2)] {
            let selection = NSRange(location: range.lowerBound, length: range.count)
            guard editor.setSelection(selection), let item = editor.stageSelectedTextDrag() else {
                throw CaptureError.editBoundary("stage selected text drag")
            }
            board.clearContents()
            let original = source as NSString
            let selected = original.substring(with: selection)
            guard board.writeObjects([item]), board.string(forType: .string)?.utf8.elementsEqual(selected.utf8) == true else {
                throw CaptureError.editBoundary("lazy drag text matches the retained selection")
            }
            let inside = try drag(surface, window: window, offset: range.lowerBound + 1)
            inside.draggingSource = editor
            inside.draggingSourceOperationMask = [.copy, .move]
            guard editor.draggingEntered(inside).isEmpty, !editor.performDragOperation(inside),
                  editor.document.snapshot().matchesText(source) else { throw CaptureError.editBoundary("drop inside dragged range") }
            let move = try drag(surface, window: window, offset: offset)
            move.draggingSource = editor
            move.draggingSourceOperationMask = [.copy, .move]
            let destination = offset < range.lowerBound ? offset : offset - range.count
            let remaining = original.replacingCharacters(in: selection, with: "") as NSString
            let expected = remaining.replacingCharacters(in: NSRange(location: destination, length: 0), with: selected)
            guard editor.draggingEntered(move) == .move, editor.performDragOperation(move),
                  editor.document.snapshot().matchesText(expected),
                  editor.sourceSelection == NSRange(location: destination, length: range.count) else {
                throw CaptureError.editBoundary("atomic same-editor move")
            }
            history.undo()
            guard editor.document.snapshot().matchesText(source), editor.sourceSelection == selection else {
                throw CaptureError.editBoundary("same-editor move Undo")
            }
        }
        guard editor.setSelection(initial), let item = editor.stageSelectedTextDrag() else {
            throw CaptureError.editBoundary("stage text copy")
        }
        board.clearContents()
        guard board.writeObjects([item]) else { throw CaptureError.editBoundary("same-editor copy board") }
        let copy = try drag(surface, window: window, offset: 8)
        copy.draggingSource = editor
        copy.draggingSourceOperationMask = [.copy, .move]
        guard editor.draggingEntered(copy) == .move else { throw CaptureError.editBoundary("same-editor copy hover") }
        copy.draggingSourceOperationMask = .copy
        history.groupsByEvent = false
        history.beginUndoGrouping()
        let copied = editor.draggingUpdated(copy) == .copy && editor.performDragOperation(copy)
        history.endUndoGrouping()
        let expectedCopy = (source as NSString).replacingCharacters(in: NSRange(location: 8, length: 0), with: "café")
        guard copied, editor.document.snapshot().matchesText(expectedCopy),
              editor.sourceSelection == NSRange(location: 8, length: 4) else {
            throw CaptureError.editBoundary("copy modifier preserves the original selection's bytes")
        }
        history.undo()
        guard editor.document.snapshot().matchesText(source) else { throw CaptureError.editBoundary("same-editor copy Undo") }
        print("Matched NSTextView text drops and Undo, and rejected revoked, stale and move-only drags.")
        print("Verified staged drag data, same-editor copy, and a single Undo for same-editor moves in both directions.")
        #if HICKORY_EDITOR_COLLABORATION
        try verifyCollaborativeTextDrop()
        #endif
    }

    #if HICKORY_EDITOR_COLLABORATION
    @MainActor private static func verifyCollaborativeTextDrop() throws {
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        let seed = "one 🐝\r\ncafé second\r\n"
        let origin = RustEditorSurface(replica: RustEditorReplica(clientID: 1901), font: font)
        var seedPacket: Data?
        origin.editor.didProduceUpdate = { seedPacket = $0 }
        origin.editor.insertText(seed)
        let local = RustEditorSurface(replica: RustEditorReplica(clientID: 1902), font: font)
        let remote = RustEditorSurface(replica: RustEditorReplica(clientID: 1903), font: font)
        let window = mountRoom(local)
        defer { window.orderOut(nil) }
        let a = local.editor, b = remote.editor
        guard let seedPacket, a.applyRemote(seedPacket), b.applyRemote(seedPacket),
              a.document.snapshot().matchesText(seed), b.document.snapshot().matchesText(seed),
              !a.canReplayUndo(redo: false) else { throw CaptureError.editBoundary("seed drag replicas") }
        var updatesA: [Data] = [], updatesB: [Data] = []
        a.didProduceUpdate = { updatesA.append($0) }
        b.didProduceUpdate = { updatesB.append($0) }
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        func reached(_ expected: String) -> Bool {
            a.document.snapshot().matchesText(expected) && b.document.snapshot().matchesText(expected)
        }
        let original = seed as NSString
        let bee = original.range(of: "🐝")
        let offset = original.range(of: "second").location + 2
        let moved = (original.replacingCharacters(in: bee, with: "") as NSString)
            .replacingCharacters(in: NSRange(location: offset - bee.length, length: 0), with: "🐝")
        let drag = try TextDropWitness.stageMove(in: a, range: bee, offset: offset, board: board)
        guard a.performDragOperation(drag), updatesA.count == 1, updatesB.isEmpty,
              b.applyRemote(updatesA[0]), reached(moved),
              a.sourceSelection == NSRange(location: offset - bee.length, length: bee.length) else {
            throw CaptureError.editBoundary("one replica update for a text move")
        }
        b.setCaret(0)
        b.insertText("λ")
        guard updatesB.count == 1, a.applyRemote(updatesB[0]), reached("λ" + moved),
              a.replayUndo(redo: false), updatesA.count == 2, b.applyRemote(updatesA[1]),
              reached("λ" + seed), !a.canReplayUndo(redo: false) else {
            throw CaptureError.editBoundary("replica move Undo preserves peer source")
        }
        guard a.replayUndo(redo: true), updatesA.count == 3, b.applyRemote(updatesA[2]),
              reached("λ" + moved) else { throw CaptureError.editBoundary("replica move Redo") }

        let stale = try TextDropWitness.stageMove(in: a, range: (("λ" + moved) as NSString).range(of: "🐝"), offset: 1, board: board)
        b.setCaret(b.document.snapshot().length)
        b.insertText("!")
        guard updatesB.count == 2, a.applyRemote(updatesB[1]), !a.prepareForDragOperation(stale),
              !a.performDragOperation(stale), updatesA.count == 3, reached("λ" + moved + "!") else {
            throw CaptureError.editBoundary("peer edit retires a prepared move")
        }
        print("Verified one Yrs move update, peer-preserving Undo and Redo, and refusal after a remote edit.")
    }
    #endif

    @MainActor fileprivate static func verifyHoverGeometry() async throws {
        let text = "visible text\nBefore $x$ after\n| Name |\n| --- |\n" + String(repeating: "next source row\n", count: 250)
        let (window, mounted) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = mounted.editor as? RustEditorView else { throw CaptureError.focus }
        let base = editor.document.snapshot()
        let inlineRange = (text as NSString).range(of: "$x$")
        let inline = NSButton(title: "Equation", target: nil, action: nil)
        let table = NSButton(title: "Table", target: nil, action: nil)
        var report: (@MainActor (CGSize) -> Void)?
        let widget = EditorInlineView(line: 1, range: inlineRange.location..<NSMaxRange(inlineRange), id: "hover-inline") {
            report = $0
            return inline
        }
        let tableBlock = EditorBlock(lines: 2..<4, height: 42, viewID: "hover-table") { table }
        guard editor.textCursorRegions() == [editor.visibleRect],
              editor.present(source: base, blocks: [tableBlock], styles: [], inlineViews: [widget]),
              table.superview === editor, inline.superview === editor, inline.alphaValue == 0,
              let report else { throw CaptureError.editBoundary("mount cursor fixtures") }
        func centre(_ rect: NSRect) -> NSPoint { NSPoint(x: rect.midX, y: rect.midY) }
        func hasTextCursor(at point: NSPoint) -> Bool { editor.textCursorRegions().contains { $0.contains(point) } }
        guard !hasTextCursor(at: centre(table.frame)), hasTextCursor(at: centre(inline.frame)),
              hasTextCursor(at: NSPoint(x: editor.visibleRect.midX, y: editor.visibleRect.minY + 3))
        else { throw CaptureError.editBoundary("opening cursor regions") }
        report(NSSize(width: 80, height: 12))
        for _ in 0..<80 where inline.alphaValue == 0 { try await Task.sleep(for: .milliseconds(10)) }
        guard inline.alphaValue == 1, !hasTextCursor(at: centre(inline.frame)),
              editor.textCursorRegions().allSatisfy({ !$0.intersects(inline.frame) && !$0.intersects(table.frame) })
        else { throw CaptureError.editBoundary("measured preview cursor exclusion") }

        let selection = editor.sourceSelection
        guard editor.scroll(toLine: 200), inline.superview == nil, table.superview == nil,
              editor.textCursorRegions() == [editor.visibleRect], editor.sourceSelection == selection,
              base.matches(editor.document.snapshot())
        else { throw CaptureError.editBoundary("retire offscreen cursor exclusions") }
        print("Verified AppKit I-beam regions before, during and after mounted rich previews.")
    }

    @MainActor fileprivate static func verifyContextMenu() throws {
        let source = "café, alpha_beta don't 😀\r\nsecond line\n"
        let selected = NSRange(location: 0, length: 10)
        let commands = ["cut:", "copy:", "paste:", "pasteAsPlainText:"]
        func require(_ condition: Bool, _ stage: String) throws {
            guard condition else { throw CaptureError.editBoundary(stage) }
        }
        func menu(_ surface: Surface, in window: NSWindow, offset: Int, control: Bool = false) throws -> NSMenu {
            guard let input = surface.editor as? NSTextInputClient else { throw CaptureError.focus }
            let rect = input.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
            let point = window.convertPoint(fromScreen: NSPoint(x: rect.minX + 1, y: rect.midY))
            guard let event = NSEvent.mouseEvent(
                with: control ? .leftMouseDown : .rightMouseDown, location: point, modifierFlags: control ? .control : [],
                timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
                context: nil, eventNumber: 0, clickCount: 1, pressure: 1
            ), let contextual = surface.editor.menu(for: event) else { throw CaptureError.editBoundary("contextual menu") }
            contextual.update()
            return contextual
        }
        func matched(_ menu: NSMenu) -> [String] {
            menu.items.compactMap { $0.action.map(NSStringFromSelector) }.filter { commands.contains($0) }
        }
        let (nativeWindow, native) = try mount(text: source, rust: false)
        defer { nativeWindow.orderOut(nil) }
        guard let textView = native.editor as? NSTextView, let container = textView.textContainer else { throw CaptureError.focus }
        textView.layoutManager?.ensureLayout(for: container)
        textView.setSelectedRange(selected)
        let nativeItems = matched(try menu(native, in: nativeWindow, offset: 2))
        try require(native.selection() == selected && nativeItems == commands, "native contextual selection and command order")
        _ = try menu(native, in: nativeWindow, offset: 19, control: true)
        let word = native.selection()
        try require(word == NSRange(location: 17, length: 5), "native Control-click selection")
        nativeWindow.orderOut(nil)

        let (rustWindow, rust) = try mount(text: source, rust: true)
        defer { rustWindow.orderOut(nil) }
        guard let editor = rust.editor as? RustEditorView, let history = editor.undoManager else { throw CaptureError.focus }
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        editor.privatePasteboard = board
        history.groupsByEvent = false
        _ = editor.setSelection(selected)
        let inside = try menu(rust, in: rustWindow, offset: 2)
        try require(matched(inside) == nativeItems && rust.selection() == selected, "context menu preserves the clicked selection")
        let outside = try menu(rust, in: rustWindow, offset: 19, control: true)
        try require(rust.selection() == word, "Control-click selects the same word as AppKit")
        func item(_ command: String, in menu: NSMenu) throws -> NSMenuItem {
            guard let item = menu.items.first(where: { $0.action.map(NSStringFromSelector) == command }),
                  item.target === editor else { throw CaptureError.editBoundary("context command target") }
            return item
        }
        func invoke(_ item: NSMenuItem) throws {
            guard let action = item.action,
                  NSApp.sendAction(action, to: item.target, from: item) else { throw CaptureError.editBoundary("context command dispatch") }
        }
        try require(board.setString("untouched", forType: .string), "private contextual clipboard")
        editor.permitsEdit = { false }
        outside.update()
        let cut = try item("cut:", in: outside), copy = try item("copy:", in: outside)
        let paste = try item("pasteAsPlainText:", in: outside)
        try require(!cut.isEnabled && copy.isEnabled && !paste.isEnabled, "context commands follow read-only authority")
        try invoke(cut)
        try invoke(paste)
        try require(rust.readState().0 == source && board.string(forType: .string) == "untouched", "revoked context writes")
        try invoke(copy)
        try require(board.string(forType: .string) == "don't", "contextual copy reads exact source")

        editor.permitsEdit = { true }
        try require(board.setString("改🐝", forType: .string), "private replacement")
        outside.update()
        try require(paste.isEnabled, "paste available after authority returns")
        history.beginUndoGrouping()
        try invoke(paste)
        history.endUndoGrouping()
        try require(rust.readState().0.utf8.elementsEqual(source.replacingOccurrences(of: "don't", with: "改🐝").utf8),
                    "paste and match style writes the exact revision")
        history.undo()
        try require(rust.readState().0.utf8.elementsEqual(source.utf8) && rust.selection() == word, "contextual Undo")
        print("Matched AppKit contextual clipboard commands and selection, and verified guarded clipboard actions and Undo.")
    }

    @MainActor fileprivate static func verifyEditActions() throws {
        let source = "🐝\r\ncafe\u{301}\nend"
        func check(_ condition: Bool, _ stage: String) throws {
            guard condition else { throw CaptureError.editBoundary(stage) }
        }
        func deleteSequence(rust: Bool) throws -> ([String], [NSRange]) {
            let (window, surface) = try mount(text: source, rust: rust)
            defer { window.orderOut(nil) }
            surface.placeCaret(0)
            var snapshots: [String] = [], selections: [NSRange] = []
            for _ in 0..<3 {
                try sendKey(117, "\u{F728}", [], to: window)
                let (text, selection) = surface.readState()
                snapshots.append(text)
                selections.append(selection)
            }
            let selected = window.firstResponder?.tryToPerform(#selector(NSResponder.selectAll(_:)), with: nil)
            try check(selected == true, "Select All in the responder chain")
            selections.append(surface.selection())
            return (snapshots, selections)
        }
        let native = try deleteSequence(rust: false), rust = try deleteSequence(rust: true)
        try check(rust.0.map { Array($0.utf8) } == native.0.map { Array($0.utf8) } && rust.1 == native.1,
                  "native forward delete and Select All; expected \(native), got \(rust)")
        try check(rust.0 == ["\r\ncafe\u{301}\nend", "cafe\u{301}\nend", "afe\u{301}\nend"] && rust.1.last == NSRange(location: 0, length: 8),
                  "deleting an entire emoji and CRLF, then selecting the remaining source")

        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView, let history = editor.undoManager else { throw CaptureError.focus }
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        editor.privatePasteboard = board
        let copy = #selector(NSText.copy(_:)), cut = #selector(NSText.cut(_:)), paste = #selector(NSText.paste(_:))
        func invoke(_ action: Selector) throws {
            try check(window.firstResponder?.tryToPerform(action, with: nil) == true, "clipboard responder \(action)")
        }
        func enabled(_ action: Selector) -> Bool {
            editor.validateUserInterfaceItem(NSMenuItem(title: "", action: action, keyEquivalent: ""))
        }
        try check(!enabled(copy) && !enabled(cut) && !enabled(paste), "empty clipboard menu state")
        let range = NSRange(location: 0, length: 4)
        let saved = "🐝\r\n"
        _ = editor.setSelection(range)
        editor.permitsEdit = { false }
        try check(board.setString("untouched", forType: .string), "private pasteboard setup")
        try check(enabled(copy) && !enabled(cut) && !enabled(paste), "read-only clipboard menu state")
        try invoke(cut)
        try invoke(paste)
        try check(board.string(forType: .string) == "untouched" && surface.readState().0 == source && surface.selection() == range,
                  "refused clipboard actions preserve source, selection, and pasteboard")
        try invoke(copy)
        try check(board.string(forType: .string)?.utf8.elementsEqual(saved.utf8) == true, "exact read-only copy")

        editor.permitsEdit = { true }
        history.groupsByEvent = false
        history.beginUndoGrouping()
        try invoke(cut)
        history.endUndoGrouping()
        try check(surface.readState().0.utf8.elementsEqual(source.utf8.dropFirst(saved.utf8.count)) && surface.selection().length == 0,
                  "cut removes the selected bytes")
        try check(board.string(forType: .string)?.utf8.elementsEqual(saved.utf8) == true, "cut writes the selected bytes")
        history.undo()
        try check(surface.readState().0.utf8.elementsEqual(source.utf8) && surface.selection() == range, "undo restores the cut source")
        history.redo()
        try check(enabled(paste), "editable paste menu state")
        history.beginUndoGrouping()
        try invoke(paste)
        history.endUndoGrouping()
        try check(surface.readState().0.utf8.elementsEqual(source.utf8) && surface.selection() == NSRange(location: 4, length: 0),
                  "paste restores exact emoji and CRLF")
    }
}
#endif
</host:copy>

Mount a document with many nested styles and compare the pixels from worker
preparation with the synchronous presentation API. Attach it at a scrolled
viewport, check selection and scroll stability, and refuse both an incomplete
palette and a superseded source revision.

<host:copy id="editor-appkit-style-index-witness">
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor fileprivate static func verifyStyleIndex() async throws {
        let row = "🐝 styled row\n"
        let lines = 40_000
        let text = String(repeating: row, count: lines)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let source = editor.document.snapshot()
        editor.setCaret(row.utf16.count * 20_000 + 2)
        let viewport = surface.scroll.contentView.bounds.origin
        let selection = editor.sourceSelection
        let palette: [[NSAttributedString.Key: Any]] = [
            [.foregroundColor: NSColor.systemGreen], [.foregroundColor: NSColor.linkColor],
        ]
        let spans = (0..<lines).flatMap { index -> [EditorStyleIndex.Span] in
            let start = index * row.utf16.count
            return [.init(range: start..<(start + 12), paletteIndex: 0),
                    .init(range: (start + 3)..<(start + 9), paletteIndex: 1)]
        }
        let synchronous = spans.enumerated().map { EditorSpan(range: $0.element.range, attributes: palette[$0.offset % 2]) }
        let clock = ContinuousClock()
        let start = clock.now
        guard editor.present(source: source, blocks: [], styles: synchronous) else {
            throw CaptureError.editBoundary("synchronous style presentation")
        }
        let synchronousTime = start.duration(to: clock.now)
        let reference = try render(surface).representation(using: .png, properties: [:])
        let indexed = await Task.detached { EditorStyleIndex(source: source, spans: spans) }.value
        guard let indexed, !editor.present(blocks: [], styles: indexed, palette: [palette[0]]) else {
            throw CaptureError.editBoundary("indexed style palette validation")
        }
        let attach = clock.now
        guard editor.present(blocks: [], styles: indexed, palette: palette) else {
            throw CaptureError.editBoundary("indexed style presentation")
        }
        let attachTime = attach.duration(to: clock.now)
        let captured = try render(surface).representation(using: .png, properties: [:])
        guard reference != nil, captured == reference,
              editor.sourceSelection == selection, surface.scroll.contentView.bounds.origin == viewport else {
            throw CaptureError.editBoundary("indexed style pixels, selection, and viewport")
        }
        guard EditorStyleIndex(source: source, spans: [.init(range: 1..<2, paletteIndex: 0)]) == nil else {
            throw CaptureError.editBoundary("indexed style rejects a split surrogate")
        }
        editor.synchronize(source: text, selection: selection)
        guard !editor.present(blocks: [], styles: indexed, palette: palette) else {
            throw CaptureError.editBoundary("indexed style rejects superseded source")
        }
        print("\(spans.count) style spans: synchronous main-thread presentation \(synchronousTime), pre-indexed attachment \(attachTime).")
    }
}
#endif
</host:copy>

Compare line-edge keys and horizontal hit testing against mounted AppKit.
Then pan a long Rust row without moving its selection, click a source position
far from both ends, and jump to the visible tail to edit before CRLF.
In the wrapped profile, Command–Right stops at the end of the current visual
row. Compare the first stop with NSTextView, then start inside the final
fragment to exercise the token tail and its source hit.

<host:copy id="editor-appkit-long-line-witness">
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor private static func prepareHorizontalReference(_ surface: Surface, repeatingTabs: Bool = false) throws -> NSTextView {
        guard let stock = surface.editor as? NSTextView else { throw CaptureError.focus }
        stock.isHorizontallyResizable = true
        stock.autoresizingMask = []
        stock.maxSize = NSSize(width: 1_000_000, height: 1_000_000)
        stock.textContainer?.widthTracksTextView = false
        stock.textContainer?.containerSize = stock.maxSize
        surface.scroll.hasHorizontalScroller = true
        if repeatingTabs {
            let paragraph = NSMutableParagraphStyle()
            paragraph.defaultTabInterval = NSParagraphStyle.default.tabStops.first?.location ?? 28
            stock.defaultParagraphStyle = paragraph
            stock.textStorage?.addAttribute(.paragraphStyle, value: paragraph,
                                            range: NSRange(location: 0, length: stock.string.utf16.count))
        }
        if let container = stock.textContainer { stock.layoutManager?.ensureLayout(for: container) }
        if repeatingTabs, let container = stock.textContainer, let manager = stock.layoutManager {
            stock.frame.size.width = manager.usedRect(for: container).width
        } else {
            let width = (stock.string as NSString).size(withAttributes: [.font: stock.font ?? NSFont.systemFont(ofSize: 14)]).width
            stock.frame.size.width = width + 10
        }
        return stock
    }

    @MainActor fileprivate static func verifyLongLine(in folder: URL) throws {
        func lineEdges(rust: Bool) throws -> [NSRange] {
            let (window, surface) = try mount(text: "first\r\ncafé 😀 tail\r\nthird\r\n", rust: rust)
            defer { window.orderOut(nil) }
            surface.placeCaret(10)
            var result: [NSRange] = []
            for (code, key, flags) in [(UInt16(124), "\u{F703}", NSEvent.ModifierFlags.command),
                                       (123, "\u{F702}", [.command, .shift]), (123, "\u{F702}", .command)] {
                try sendKey(code, key, flags, to: window, throughApplication: rust)
                result.append(surface.selection())
            }
            return result
        }
        let native = try lineEdges(rust: false)
        let actual = try lineEdges(rust: true)
        guard actual == native, actual.first?.location == "first\r\ncafé 😀 tail".utf16.count else {
            throw CaptureError.editBoundary("line edge keys; AppKit \(native), Rust \(actual)")
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)

        func horizontalHit(rust: Bool) throws -> Int {
            let text = String(repeating: "0123456789", count: 300)
            let (window, surface) = try mount(text: text, rust: rust)
            defer { window.orderOut(nil) }
            if !rust { _ = try prepareHorizontalReference(surface) }
            guard let input = surface.editor as? any NSTextInputClient, surface.scroll.hasHorizontalScroller else {
                throw CaptureError.editBoundary("mounted horizontal scroll views")
            }
            surface.placeCaret(0)
            let clip = surface.scroll.contentView
            clip.scroll(to: NSPoint(x: 2000, y: 0))
            surface.scroll.reflectScrolledClipView(clip)
            guard clip.bounds.minX == 2000, surface.selection().location == 0 else {
                throw CaptureError.editBoundary("clip pan without moving the source caret (Rust \(rust), x \(clip.bounds.minX), width \(clip.documentRect.width), selection \(surface.selection()))")
            }
            let pointer = surface.editor.convert(NSPoint(x: clip.bounds.minX + 160, y: 8), to: nil)
            _ = try record(rust ? "rust-horizontal" : "appkit-horizontal", surface: surface, in: folder)
            let hit = input.characterIndex(for: window.convertPoint(toScreen: pointer))
            guard let wheel = CGEvent(scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 2, wheel1: 0, wheel2: -180, wheel3: 0),
                  let event = NSEvent(cgEvent: wheel) else { throw CaptureError.keyEvent }
            surface.scroll.scrollWheel(with: event)
            guard clip.bounds.minX > 2000, surface.selection().location == 0 else {
                throw CaptureError.editBoundary("horizontal scroll event without moving source selection (Rust \(rust), x \(clip.bounds.minX))")
            }
            return hit
        }
        let stockHit = try horizontalHit(rust: false)
        let rustHit = try horizontalHit(rust: true)
        guard stockHit == rustHit, rustHit > 200 else {
            throw CaptureError.editBoundary("horizontal hit comparison; AppKit \(stockHit), Rust \(rustHit)")
        }

        let head = "short\r\n"
        let row = String(repeating: "ab", count: 450_000) + " RUST TAIL 🐝"
        let source = head + row + "\r\nnext\r\n"
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let tail = head.utf16.count + row.utf16.count
        editor.setCaret(head.utf16.count + 2)
        let clip = surface.scroll.contentView
        clip.scroll(to: NSPoint(x: (clip.documentRect.width - clip.bounds.width) / 2, y: 0))
        surface.scroll.reflectScrolledClipView(clip)
        let middle = head.utf16.count + 450_000
        let middleRect = editor.firstRect(forCharacterRange: NSRange(location: middle, length: 0), actualRange: nil)
        let middlePoint = editor.convert(window.convertFromScreen(middleRect), from: nil)
        guard !middleRect.isEmpty, middlePoint.intersects(editor.visibleRect), editor.sourceSelection.location == head.utf16.count + 2,
              editor.characterIndex(for: NSPoint(x: middleRect.minX + 0.1, y: middleRect.midY)) == middle else {
            throw CaptureError.editBoundary("horizontal pan and source mapping at the middle of an oversized line")
        }
        _ = try record("long-line-middle", surface: surface, in: folder)
        guard let middleClick = NSEvent.mouseEvent(with: .leftMouseDown,
            location: window.convertPoint(fromScreen: NSPoint(x: middleRect.minX + 0.1, y: middleRect.midY)),
            modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber, context: nil,
            eventNumber: 0, clickCount: 1, pressure: 1) else { throw CaptureError.keyEvent }
        editor.mouseDown(with: middleClick)
        guard editor.sourceSelection.location == middle else { throw CaptureError.editBoundary("click the panned source slice") }
        try sendKey(124, "\u{F703}", .command, to: window, throughApplication: true)
        guard editor.sourceSelection.location == tail,
              let rowFrame = editor.visibleSourceRows().first(where: { $0.line == 1 }) else {
            throw CaptureError.editBoundary("jump to the long row's last source position")
        }
        _ = try record("long-line-tail", surface: surface, in: folder)
        let point = CGPoint(x: editor.visibleRect.maxX - 1, y: editor.visibleRect.minY + rowFrame.y + rowFrame.height / 2)
        guard let click = NSEvent.mouseEvent(with: .leftMouseDown, location: editor.convert(point, to: nil),
            modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber, context: nil,
            eventNumber: 0, clickCount: 1, pressure: 1) else { throw CaptureError.keyEvent }
        editor.mouseDown(with: click)
        guard editor.sourceSelection.location == tail else { throw CaptureError.editBoundary("pointer hit on the rendered tail") }
        try sendKey(7, "x", [], to: window)
        guard surface.readState().0.utf8.elementsEqual((head + row + "x\r\nnext\r\n").utf8) else {
            throw CaptureError.editBoundary("edit the long row before CRLF")
        }
        try sendKey(123, "\u{F702}", .command, to: window, throughApplication: true)
        guard editor.sourceSelection.location == head.utf16.count, clip.bounds.minX == 0 else {
            throw CaptureError.editBoundary("return to the long row's first source position")
        }
        clip.scroll(to: NSPoint(x: 1000, y: 0))
        surface.scroll.reflectScrolledClipView(clip)
        editor.wrapsSourceLines = true
        guard clip.bounds.minX == 0, !surface.scroll.hasHorizontalScroller else {
            throw CaptureError.editBoundary("wrap profile removes the horizontal axis (x \(clip.bounds.minX), scrollbar \(surface.scroll.hasHorizontalScroller))")
        }

        let token = String(repeating: "w", count: 180)
        let tokenSource = token + "\r\nnext\r\n"
        let tokenEnd = NSRange(location: token.utf16.count, length: 0)
        func nativeTokenStops() throws -> (first: NSRange, last: NSRange) {
            let (stockWindow, stock) = try mount(text: tokenSource, rust: false)
            defer { stockWindow.orderOut(nil) }
            stock.placeCaret(0)
            try sendKey(124, "\u{F703}", .command, to: stockWindow)
            let first = stock.selection()
            stock.placeCaret(tokenEnd.location - 1)
            try sendKey(124, "\u{F703}", .command, to: stockWindow)
            return (first, stock.selection())
        }
        let stops = try nativeTokenStops()
        guard stops.first.location > 0, stops.first.location < tokenEnd.location, stops.last == tokenEnd else {
            throw CaptureError.editBoundary("AppKit reference has distinct visual row and token ends: \(stops)")
        }
        window.makeKeyAndOrderFront(nil)
        editor.synchronize(source: tokenSource, selection: NSRange(location: 0, length: 0))
        try sendKey(124, "\u{F703}", .command, to: window, throughApplication: true)
        guard editor.sourceSelection == stops.first else {
            throw CaptureError.editBoundary("wrapped Command–Right: AppKit \(stops.first), Rust \(editor.sourceSelection)")
        }
        editor.setCaret(tokenEnd.location - 1)
        try sendKey(124, "\u{F703}", .command, to: window, throughApplication: true)
        let tokenCaret = editor.firstRect(forCharacterRange: tokenEnd, actualRange: nil)
        let tailPoint = NSPoint(x: tokenCaret.minX - 0.1, y: tokenCaret.midY)
        let localTail = editor.convert(window.convertPoint(fromScreen: tailPoint), from: nil)
        guard editor.sourceSelection == tokenEnd, !tokenCaret.isEmpty, editor.visibleRect.contains(localTail),
              editor.characterIndex(for: tailPoint) == tokenEnd.location, clip.bounds.minX == 0 else {
            throw CaptureError.editBoundary("wrapped profile did not reveal and hit the end of an unbreakable token")
        }
        _ = try record("wrapped-token-tail", surface: surface, in: folder)
        try sendKey(7, "x", [], to: window)
        guard surface.readState().0.utf8.elementsEqual((token + "x\r\nnext\r\n").utf8) else {
            throw CaptureError.editBoundary("edit the visible token tail in the wrapped profile")
        }
        print("Matched AppKit line-edge shortcuts and horizontal hit \(rustHit), and edited a \(row.utf16.count)-unit row at its visible tail.")
        print("Matched AppKit's wrapped stops at \(stops.first.location) and \(stops.last.location), then hit-tested and edited the token tail.")
    }

    @MainActor fileprivate static func verifyHorizontalMetrics(in folder: URL) async throws {
        let phrase = "width 日本語 🐝 89 "
        let text = String(repeating: phrase, count: 900)
        let target = 700 * phrase.utf16.count + "width ".utf16.count
        let targetRange = NSRange(location: target, length: 0)
        let (nativeWindow, native) = try mount(text: text, rust: false)
        defer { nativeWindow.orderOut(nil) }
        let stock = try prepareHorizontalReference(native)
        native.placeCaret(target)
        let expected = stock.convert(nativeWindow.convertFromScreen(stock.firstRect(forCharacterRange: targetRange, actualRange: nil)), from: nil).minX
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let clip = surface.scroll.contentView
        func caretX() -> CGFloat {
            let screen = editor.firstRect(forCharacterRange: targetRange, actualRange: nil)
            return editor.convert(window.convertFromScreen(screen), from: nil).minX
        }
        editor.setCaret(target)
        let initialX = caretX()
        let relativeX = initialX - clip.bounds.minX
        guard abs(initialX - expected) > 100, clip.bounds.minX > 0, relativeX >= 0, relativeX <= clip.bounds.width else {
            throw CaptureError.editBoundary("provisional horizontal viewport (estimated \(initialX), native \(expected), relative \(relativeX))")
        }
        for _ in 0..<250 where abs(caretX() - expected) > 0.5 { try await Task.sleep(for: .milliseconds(10)) }
        let measured = caretX()
        guard abs(measured - expected) <= 0.5, abs(measured - clip.bounds.minX - relativeX) <= 0.5,
              editor.sourceSelection == targetRange, surface.readState().0 == text else {
            throw CaptureError.editBoundary("measured source anchor (Rust \(measured), native \(expected), relative \(measured - clip.bounds.minX), previous \(relativeX))")
        }
        let rect = editor.firstRect(forCharacterRange: targetRange, actualRange: nil)
        let hit = editor.characterIndex(for: NSPoint(x: rect.minX + 0.25, y: rect.midY))
        guard hit == target else { throw CaptureError.editBoundary("pointer hit after horizontal measurement") }

        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let nativeClip = native.scroll.contentView
        nativeClip.scroll(to: NSPoint(x: clip.bounds.minX, y: 0))
        native.scroll.reflectScrolledClipView(nativeClip)
        _ = try record("appkit-mixed-width", surface: native, in: folder)
        _ = try record("rust-mixed-width", surface: surface, in: folder)

        let replacement = "short replacement\n"
        editor.synchronize(source: text + "新", selection: .init(location: 0, length: 0))
        editor.synchronize(source: replacement, selection: .init(location: 0, length: 0))
        try await Task.sleep(for: .milliseconds(60))
        guard !surface.scroll.hasHorizontalScroller, abs(clip.bounds.minX) < 0.5, surface.readState().0 == replacement else {
            throw CaptureError.editBoundary("superseded horizontal measurement cannot widen replacement source (bar \(surface.scroll.hasHorizontalScroller), x \(clip.bounds.minX), width \(clip.documentRect.width), source length \(surface.readState().0.utf16.count))")
        }
        print("Matched AppKit's horizontal coordinate on a \(text.utf16.count)-unit mixed-width row and retained the source caret as metrics arrived.")
    }

    @MainActor fileprivate static func verifyHorizontalTabs(in folder: URL) async throws {
        let phrase = "let\tx\t= 日本語\t🐝\t"
        let text = String(repeating: phrase, count: 180)
        let target = 137 * phrase.utf16.count + "let\tx\t".utf16.count
        let targetRange = NSRange(location: target, length: 0)
        let (nativeWindow, native) = try mount(text: text, rust: false)
        defer { nativeWindow.orderOut(nil) }
        let stock = try prepareHorizontalReference(native, repeatingTabs: true)
        native.placeCaret(target)
        let nativeRect = stock.firstRect(forCharacterRange: targetRange, actualRange: nil)
        let expected = stock.convert(nativeWindow.convertFromScreen(nativeRect), from: nil).minX
        guard nativeRect.height > 0, expected > 1000 else { throw CaptureError.editBoundary("native repeating tab ruler at a distant column") }
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        func caretX(_ range: NSRange) -> CGFloat {
            let screen = editor.firstRect(forCharacterRange: range, actualRange: nil)
            return editor.convert(window.convertFromScreen(screen), from: nil).minX
        }
        editor.setCaret(target)
        for _ in 0..<250 where abs(caretX(targetRange) - expected) > 0.5 { try await Task.sleep(for: .milliseconds(10)) }
        let actual = caretX(targetRange)
        guard abs(actual - expected) <= 0.5, editor.sourceSelection == targetRange else {
            throw CaptureError.editBoundary("repeating tab coordinate (AppKit \(expected), Rust \(actual))")
        }
        let clip = surface.scroll.contentView
        let oldX = clip.bounds.minX
        clip.scroll(to: NSPoint(x: oldX - 186, y: 0))
        surface.scroll.reflectScrolledClipView(clip)
        guard abs(caretX(targetRange) - expected) <= 0.5 else {
            throw CaptureError.editBoundary("tab rulers keep their phase across viewport slices")
        }
        let pannedRect = editor.firstRect(forCharacterRange: targetRange, actualRange: nil)
        guard editor.characterIndex(for: NSPoint(x: pannedRect.minX + 0.25, y: pannedRect.midY)) == target else {
            throw CaptureError.editBoundary("hit the source position after a far tab")
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let nativeClip = native.scroll.contentView
        nativeClip.scroll(to: NSPoint(x: clip.bounds.minX, y: 0))
        native.scroll.reflectScrolledClipView(nativeClip)
        _ = try record("appkit-tabbed-line", surface: native, in: folder)
        _ = try record("rust-tabbed-line", surface: surface, in: folder)

        let giant = String(repeating: "id\t", count: 200_000) + "tail\r\n"
        let giantTarget = 480_000
        let giantRange = NSRange(location: giantTarget, length: 0)
        let ruler = NSParagraphStyle.default.tabStops.first?.location ?? 28
        let giantX = CGFloat(giantTarget / 3) * ruler + 5
        editor.synchronize(source: giant, selection: .init(location: 0, length: 0))
        let style = EditorSpan(range: 0..<(giant.utf16.count - 2), attributes: [.foregroundColor: NSColor.systemGreen])
        guard editor.present(source: editor.document.snapshot(), blocks: [], styles: [style], codeLines: [0]) else {
            throw CaptureError.editBoundary("install paint-only styling for the tabbed source")
        }
        editor.setCaret(giantTarget)
        for _ in 0..<250 where abs(caretX(giantRange) - giantX) > 0.5 { try await Task.sleep(for: .milliseconds(10)) }
        let actualGiant = caretX(giantRange)
        guard abs(actualGiant - giantX) <= 0.5, editor.sourceSelection == giantRange,
              surface.readState().0.utf8.elementsEqual(giant.utf8) else {
            throw CaptureError.editBoundary("measure the far column of the giant tabbed row (expected \(giantX), actual \(actualGiant))")
        }
        let giantRect = editor.firstRect(forCharacterRange: giantRange, actualRange: nil)
        let point = window.convertPoint(fromScreen: NSPoint(x: giantRect.minX + 0.25, y: giantRect.midY))
        guard let click = NSEvent.mouseEvent(with: .leftMouseDown, location: point, modifierFlags: [], timestamp: 0,
            windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1) else { throw CaptureError.keyEvent }
        editor.mouseDown(with: click)
        guard editor.sourceSelection == giantRange else { throw CaptureError.editBoundary("click the giant tabbed row") }
        _ = try record("giant-tabbed-line", surface: surface, in: folder)
        try sendKey(7, "x", [], to: window)
        let changed = editor.document.snapshot()
        let around = (giantTarget - 3)..<(giantTarget + 4)
        guard changed.length == giant.utf16.count + 1, changed.string(in: around) == "id\txid\t",
              changed.string(in: (changed.length - 6)..<changed.length) == "tail\r\n" else {
            throw CaptureError.editBoundary("edit at the measured tab column without disturbing CRLF")
        }
        print("Matched AppKit's configured tab ruler and edited a 600004-unit tabbed row at its measured source position.")
    }
}
#endif
</host:copy>

Paint the mounted editor before it needs a caret, then check the native
indicator after editing becomes available. Move the caret, select text,
withdraw editing authority and resign focus. A fixture
window controls the key-window notification so the capture can run behind the
foreground app. Capture the caret on a wrapped continuation and at the rendered
end of a much longer line. Freeze the system indicator only for the still image.

<host:copy id="editor-appkit-caret-witness">
#if HICKORY_RUST_HOST
private final class CaretFixtureWindow: NSWindow {
    private var fixtureIsKey = false
    override var isKeyWindow: Bool { fixtureIsKey }

    func setFixtureKey(_ key: Bool) {
        fixtureIsKey = key
        let name = key ? NSWindow.didBecomeKeyNotification : NSWindow.didResignKeyNotification
        NotificationCenter.default.post(name: name, object: self)
    }
}

extension AppKitReference {
    @MainActor fileprivate static func verifyCaret(in folder: URL) async throws {
        let (mountedWindow, surface) = try mount(text: "one café 🐝\nsecond line\n", rust: true, window:
            CaretFixtureWindow(contentRect: NSRect(x: 80, y: 80, width: 560, height: 220),
                               styleMask: [.titled], backing: .buffered, defer: false))
        defer { mountedWindow.orderOut(nil) }
        guard let window = mountedWindow as? CaretFixtureWindow, let editor = surface.editor as? RustEditorView else {
            throw CaptureError.focus
        }
        func nativeIndicator() -> NSTextInsertionIndicator? {
            editor.subviews.compactMap { $0 as? NSTextInsertionIndicator }.first
        }
        func waitFor(_ stage: String, _ predicate: () -> Bool) async throws {
            for _ in 0..<32 {
                if predicate() { return }
                try await Task.sleep(for: .milliseconds(10))
            }
            throw CaptureError.editBoundary("insertion indicator \(stage)")
        }
        _ = try render(surface)
        guard nativeIndicator() == nil else {
            throw CaptureError.editBoundary("a background editor created an indicator before first paint")
        }
        editor.isEditable = false
        window.setFixtureKey(true)
        await Task.yield()
        _ = try render(surface)
        guard nativeIndicator() == nil else {
            throw CaptureError.editBoundary("a focused read-only editor created an insertion indicator")
        }
        editor.isEditable = true
        try await waitFor("focus") { nativeIndicator().map { $0.displayMode == .automatic && $0.frame.height > 0 } == true }
        guard let indicator = nativeIndicator() else { throw CaptureError.focus }
        let start = indicator.frame
        editor.setCaret(3)
        try await waitFor("moves to the selected offset") { indicator.frame.minX > start.minX }
        _ = editor.setSelection(NSRange(location: 1, length: 2))
        try await waitFor("hides during selection") { indicator.displayMode == .hidden }
        editor.setCaret(3)
        try await waitFor("returns after selection") { indicator.displayMode == .automatic }
        editor.isEditable = false
        try await waitFor("hides while read-only") { indicator.displayMode == .hidden }
        editor.isEditable = true
        try await waitFor("returns when editing is available") { indicator.displayMode == .automatic }
        var permitsEdit = true
        editor.permitsEdit = { permitsEdit }
        permitsEdit = false
        editor.refreshEditingAppearance()
        try await waitFor("hides when the host withdraws write permission") { indicator.displayMode == .hidden }
        permitsEdit = true
        editor.refreshEditingAppearance()
        try await waitFor("returns when the host restores write permission") { indicator.displayMode == .automatic }
        _ = window.makeFirstResponder(nil)
        try await waitFor("hides on focus loss") { indicator.displayMode == .hidden }
        guard window.makeFirstResponder(editor) else { throw CaptureError.focus }
        try await waitFor("returns on focus gain") { indicator.displayMode == .automatic }
        window.setFixtureKey(false)
        try await waitFor("hides on key-window loss") { indicator.displayMode == .hidden }
        window.setFixtureKey(true)

        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        func captureIndicator(_ name: String) throws {
            indicator.displayMode = .visible
            defer { indicator.displayMode = .automatic }
            _ = try record(name, surface: surface, in: folder)
        }
        let prose = String(repeating: "one two three four five ", count: 12)
        editor.synchronize(source: prose, selection: NSRange(location: 0, length: 0))
        editor.wrapsSourceLines = true
        editor.setCaret(prose.utf16.count - 5)
        try await waitFor("on the wrapped continuation") {
            indicator.displayMode == .automatic && indicator.frame.minY > start.height
        }
        try captureIndicator("wrapped-caret")

        editor.wrapsSourceLines = false
        let long = String(repeating: "ab", count: 450_000) + " LONG TAIL 🐝"
        editor.synchronize(source: long, selection: NSRange(location: 0, length: 0))
        editor.setCaret(long.utf16.count)
        try await waitFor("at the right of the visible long-line tail") {
            indicator.displayMode == .automatic && indicator.frame.minY == start.minY
                && indicator.frame.maxX <= editor.visibleRect.maxX && indicator.frame.minX > editor.visibleRect.maxX - 12
        }
        try captureIndicator("long-line-caret")
        print("Verified the AppKit insertion indicator through focus, read-only state, wrapping and long-line jumps.")
    }
}
#endif
</host:copy>

## Compare marked text and guarded commit against AppKit

Replay the AppKit input-client calls against a mounted `NSTextView`, then retain
the displayed text, selection and marked range together. The caret selection is
relative to the new marked string on input and absolute when read back. In this
fixture AppKit treats the explicit replacement as a document offset even while
an earlier mark exists. Preserve this distinction in the receipt. A composition
can finish by providing new committed text or by unmarking the current text, and
native undo should restore the original source in one step. Drive the same
callbacks against either mounted editor and check that the Rust document emits
no intermediate source changes. The callback replay leaves the desktop input
source alone. The parity replay mounts both controls in light and dark
appearances and compares their records and rendered pixels at each step.

<host:copy id="editor-appkit-composition-reference">
extension AppKitReference {
    private struct CompositionStep: Encodable, Equatable {
        let action: String
        let text: String
        let selectionUTF16: [Int]
        let markedUTF16: [Int]?
        let candidateRectInEditor: [CGFloat]?
        let image: String
    }

    @MainActor @discardableResult private static func recordComposition(
        in folder: URL, rust: Bool, appearance: NSAppearance.Name = .aqua
    ) throws -> [CompositionStep] {
        let original = "a 🐝 z"
        let (window, surface) = try mount(text: original, rust: rust, appearance: appearance)
        defer { window.orderOut(nil) }
        guard surface.editor.effectiveAppearance.bestMatch(from: [.aqua, .darkAqua]) == appearance else {
            throw CaptureError.editBoundary("mounting composition in \(appearance.rawValue)")
        }
        guard let editor = surface.editor as? any NSTextInputClient else { throw CaptureError.focus }
        (surface.editor as? NSTextView)?.allowsUndo = true
        var publications = 0
        #if HICKORY_RUST_HOST
        if let host = surface.editor as? RustEditorView {
            host.documentUndoManager = UndoManager()
            host.didEdit = { _, _ in publications += 1 }
        }
        #endif
        guard let undo = surface.editor.undoManager else { throw CaptureError.editBoundary("composition undo manager") }
        undo.groupsByEvent = false
        let unspecified = NSRange(location: NSNotFound, length: 0)
        let replaced = NSRange(location: 2, length: 2)
        let endOfMark = NSRange(location: 2, length: 0)
        var steps: [CompositionStep] = []
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)

        func selectOriginal() {
            (surface.editor as? NSTextView)?.setSelectedRange(replaced)
            #if HICKORY_RUST_HOST
            _ = (surface.editor as? RustEditorView)?.setSelection(replaced)
            #endif
        }

        func observe(_ action: String, _ text: String, _ selection: [Int], marked: [Int]? = nil) throws {
            let mark = editor.markedRange()
            let markedUTF16 = editor.hasMarkedText() ? [mark.location, mark.length] : nil
            let observed = try record(action, surface: surface, in: folder)
            let visible = editor.attributedSubstring(forProposedRange: NSRange(location: 0, length: text.utf16.count), actualRange: nil)?.string
            let inputSelection = editor.selectedRange()
            let selected = [inputSelection.location, inputSelection.length]
            guard visible == text, markedUTF16 == marked, selected == selection else {
                throw CaptureError.editBoundary("composition at \(action), observed \(String(describing: visible)), selection \(selected), mark \(String(describing: markedUTF16))")
            }
            if rust {
                let expectedEdits = ["commit": 1, "undo": 2, "unmark": 3, "undo-unmark": 4, "explicit-replacement": 4]
                guard observed.text == (marked == nil ? text : original), publications == expectedEdits[action, default: 0] else {
                    throw CaptureError.editBoundary("authoritative source before or after \(action)")
                }
            }
            var candidateRect: [CGFloat]?
            if markedUTF16 != nil {
                let screen = editor.firstRect(forCharacterRange: mark, actualRange: nil)
                let rect = surface.editor.convert(window.convertFromScreen(screen), from: nil)
                guard !rect.isEmpty, rect.intersects(surface.editor.visibleRect) else {
                    throw CaptureError.editBoundary("native candidate anchor at \(action)")
                }
                candidateRect = [rect.minX, rect.minY, rect.width, rect.height]
            }
            steps.append(CompositionStep(action: action, text: text, selectionUTF16: selected,
                                         markedUTF16: markedUTF16, candidateRectInEditor: candidateRect, image: observed.image))
        }

        selectOriginal()
        try observe("selection", original, [2, 2])
        undo.beginUndoGrouping()
        editor.setMarkedText("にほ", selectedRange: endOfMark, replacementRange: unspecified)
        try observe("mark", "a にほ z", [4, 0], marked: [2, 2])
        editor.setMarkedText("日本語", selectedRange: NSRange(location: 1, length: 1), replacementRange: unspecified)
        try observe("update", "a 日本語 z", [3, 1], marked: [2, 3])
        editor.insertText("日本", replacementRange: unspecified)
        undo.endUndoGrouping()
        try observe("commit", "a 日本 z", [4, 0])
        undo.undo()
        try observe("undo", original, [4, 0])

        selectOriginal()
        undo.beginUndoGrouping()
        editor.setMarkedText("仮名", selectedRange: endOfMark, replacementRange: unspecified)
        editor.unmarkText()
        undo.endUndoGrouping()
        try observe("unmark", "a 仮名 z", [4, 0])
        undo.undo()
        try observe("undo-unmark", original, [4, 0])

        selectOriginal()
        undo.beginUndoGrouping()
        editor.setMarkedText("日本語", selectedRange: endOfMark, replacementRange: unspecified)
        editor.setMarkedText("の", selectedRange: NSRange(location: 1, length: 0),
                             replacementRange: NSRange(location: 1, length: 1))
        try observe("explicit-replacement", "aの日本語 z", [2, 0], marked: [1, 1])
        editor.unmarkText()
        undo.endUndoGrouping()

        #if HICKORY_RUST_HOST
        if let host = surface.editor as? RustEditorView {
            guard publications == 5, surface.readState().0 == "aの日本語 z" else {
                throw CaptureError.editBoundary("commit of disjoint composition ranges")
            }
            host.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
            host.cancelOperation(nil)
            guard !host.isComposingText, publications == 5, surface.readState().0 == "aの日本語 z" else {
                throw CaptureError.editBoundary("cancel without publishing source or undo")
            }
            host.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
            host.isEditable = false
            host.insertText("名", replacementRange: unspecified)
            guard !host.isComposingText, publications == 5, surface.readState().0 == "aの日本語 z" else {
                throw CaptureError.editBoundary("revoked write permission during composition")
            }
        }
        #endif
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        try encoder.encode(steps).write(to: folder.appendingPathComponent("composition.json"), options: .atomic)
        print("Captured \(steps.count) \(rust ? "Rust editor" : "native AppKit") composition states.")
        return steps
    }

    @MainActor private static func verifyCompositionParity(in folder: URL) throws {
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let appearances: [(String, NSAppearance.Name)] = [("light", .aqua), ("dark", .darkAqua)]
        func pixels(_ image: URL) throws -> Data {
            guard let bitmap = NSBitmapImageRep(data: try Data(contentsOf: image)),
                  let normalized = bitmap.representation(using: .bmp, properties: [:]) else { throw CaptureError.bitmap }
            return normalized
        }
        for (label, appearance) in appearances {
            let stockFolder = folder.appendingPathComponent("\(label)-stock")
            let rustFolder = folder.appendingPathComponent("\(label)-rust")
            let stock = try recordComposition(in: stockFolder, rust: false, appearance: appearance)
            let rust = try recordComposition(in: rustFolder, rust: true, appearance: appearance)
            guard stock.count == rust.count else { throw CaptureError.editBoundary("\(label) composition step count") }
            for (expected, actual) in zip(stock, rust) {
                guard expected == actual else {
                    throw CaptureError.editBoundary("\(label) composition state at \(expected.action)")
                }
                guard try pixels(stockFolder.appendingPathComponent(expected.image))
                    == pixels(rustFolder.appendingPathComponent(actual.image)) else {
                    throw CaptureError.editBoundary("\(label) composition pixels at \(expected.action)")
                }
            }
            print("Matched stock AppKit composition geometry and pixels in \(label) appearance.")
        }
    }
}
</host:copy>

Compose on a continuation above a mounted table. Growing the mark can add
visual rows, so the table and candidate pointer must share the resulting
geometry. Then compose immediately before an inline attachment and compare
its identity and position before, during and after the private edit.
After the mark clears, reflow the displayed equation at two widths and verify
that only changes to the equation's measured advance or source reveal reshape
the paragraph.
The wrap cache witness jumps through thousands of paragraphs in one mounted
view, then checks that an evicted range recovers the same source hit and
visual position without changing measured document height.
The same witness checks that a paragraph across both shaping limits can still
share visual rows within each group, including after an oversized physical line.
The last fixture positions the caret deep inside one wrapped row. It checks that
resizing reuses glyph measurements while pointer and accessibility coordinates
follow the new break positions. A same-length source replacement must reshape.
Prepare the large fixture's prose index on a detached task and reuse it as a
code row takes precedence over one paragraph. Pair the tall fixture's old
index with a new style revision to exercise stale-index refusal.
Then place a caret deep inside a line that exceeds the synchronous wrapping
budget. The fallback offers a usable caret before the worker replies, and
the prepared rows keep its position visible after attachment and resize.
Use more than two thousand alternating color and font spans over the long
lines so the replay also exercises the styled background layout.
Type and undo at that position while the next source revision is still
preparing its wrap rows.
Mount an equation deep in a long line and report its native width after the
raw line is readable. Reveal the source, deliver a delayed size from the
retired view, and verify that the next mount keeps the current width.
Open a long word made of combining characters to verify that an emergency
break keeps the caret and accessibility on the same source grapheme.

The mounted wrap replay also excludes a rich row in the middle of a paragraph
split into several groups. A distant group must then use separate authored
rows. Reattaching the same index without that block restores the merged rows.

<host:copy id="editor-appkit-wrapped-composition-witness">
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor private static func verifyProseEdit() throws {
        let text = "aa bb\r\ncc dddd\neeeeee\r\n\r\n" + String(repeating: "Next paragraph.\n\n", count: 200)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let original = editor.document.snapshot()
        guard let index = EditorProseIndex(source: original, paragraphs: [0..<3]),
              let styles = EditorStyleIndex(source: original, spans: []),
              editor.present(blocks: [], styles: styles, palette: [], proseIndex: index),
              let second = original.line(1) else { throw CaptureError.editBoundary("initial authored paragraph") }

        func joined() -> Bool {
            let start = editor.firstRect(forCharacterRange: NSRange(location: 0, length: 0), actualRange: nil)
            let middle = editor.firstRect(forCharacterRange: NSRange(location: second.lowerBound, length: 0), actualRange: nil)
            return !start.isEmpty && !middle.isEmpty && abs(start.midY - middle.midY) < 1 && middle.minX > start.minX
        }

        let target = second.lowerBound + 1
        let insertion = NSRange(location: target, length: 0)
        guard joined(), editor.setSelection(insertion) else { throw CaptureError.editBoundary("initial folded row") }
        editor.insertText("X", replacementRange: NSRange(location: NSNotFound, length: 0))
        let edited = (text as NSString).replacingCharacters(in: insertion, with: "X")
        guard editor.document.snapshot().matchesText(edited), joined(),
              editor.sourceSelection == NSRange(location: target + 1, length: 0) else {
            throw CaptureError.editBoundary("prose during native typing")
        }
        guard editor.replayUndo(redo: false), editor.document.snapshot().matchesText(text), joined(),
              editor.replayUndo(redo: true), editor.document.snapshot().matchesText(edited), joined() else {
            throw CaptureError.editBoundary("prose through native Undo and Redo")
        }
        guard editor.scroll(toLine: 180), editor.visibleSourceRows().first?.line == 180,
              editor.cachedWrapMeasurement(forParagraphStartingAt: 0) == nil else {
            throw CaptureError.editBoundary("evict the provisional paragraph")
        }
        let cached = editor.wrapCacheEntryCount
        guard joined(), editor.visibleSourceRows().first?.line == 180, editor.wrapCacheEntryCount == cached,
              editor.scroll(toLine: 0), joined() else {
            throw CaptureError.editBoundary("offscreen provisional caret geometry")
        }
        let current = editor.document.snapshot()
        guard let currentStyles = EditorStyleIndex(source: current, spans: []),
              !editor.present(blocks: [], styles: currentStyles, palette: [], proseIndex: index), joined(),
              editor.present(blocks: [], styles: currentStyles, palette: []), !joined() else {
            throw CaptureError.editBoundary("authoritative paragraph replacement")
        }
        guard let currentProse = EditorProseIndex(source: current, paragraphs: [0..<3]),
              editor.present(blocks: [], styles: currentStyles, palette: [], proseIndex: currentProse),
              editor.setSelection(NSRange(location: second.lowerBound, length: 0)) else {
            throw CaptureError.editBoundary("authored line start")
        }
        editor.insertText("Y", replacementRange: NSRange(location: NSNotFound, length: 0))
        guard joined(), editor.setSelection(NSRange(location: second.lowerBound, length: 0)) else {
            throw CaptureError.editBoundary("continued prose after typing at the authored line start")
        }
        guard editor.setSelection(NSRange(location: second.lowerBound + 2, length: 0)) else { throw CaptureError.focus }
        editor.insertText("\n", replacementRange: NSRange(location: NSNotFound, length: 0))
        guard joined(), !editor.visibleSourceRows().contains(where: { $0.line == 2 }),
              editor.replayUndo(redo: false), joined(),
              editor.setSelection(NSRange(location: second.lowerBound, length: 0)) else {
            throw CaptureError.editBoundary("keep paragraph flowing when Enter inserts a soft break")
        }
        editor.insertText("# ", replacementRange: NSRange(location: NSNotFound, length: 0))
        guard !joined() else { throw CaptureError.editBoundary("possible heading at the authored line start") }
        print("AppKit kept authored prose joined through typing, Undo, Redo and geometry queries, then accepted the current paragraph index.")
    }

    @MainActor private static func verifyWrapReuse() async throws {
        let header = "Header\r\n"
        let line = String(repeating: "blue and green café 🐝 after ", count: 850)
        let original = header + line
        let (window, surface) = try mount(text: original, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let initial = editor.document.snapshot()
        let baseFont = NSFont.monospacedSystemFont(ofSize: 16, weight: .regular)
        let widerFont = NSFont.monospacedSystemFont(ofSize: 19, weight: .regular)
        let caretInLine = line.utf16.count - 3
        func style(_ source: RustEditorSnapshot, start: Int, font: NSFont) -> Bool {
            guard let styles = EditorStyleIndex(source: source, spans: [
                .init(range: (start + 9)..<(start + 24), paletteIndex: 0),
            ]) else { return false }
            return editor.present(blocks: [], styles: styles, palette: [[.font: font]])
        }
        func waitForGeometry(after previous: AnyObject? = nil) async throws -> AnyObject {
            let deadline = ContinuousClock.now + .seconds(6)
            while ContinuousClock.now < deadline {
                if let current = editor.cachedLongWrapGeometry(forSourceLine: 1), current !== previous { return current }
                try await Task.sleep(for: .milliseconds(10))
            }
            throw CaptureError.editBoundary("missing or stale whole-line measurements")
        }
        let start = header.utf16.count
        let firstSelection = NSRange(location: start + caretInLine, length: 0)
        guard style(initial, start: start, font: baseFont), editor.setSelection(firstSelection) else {
            throw CaptureError.editBoundary("styled whole-line fixture")
        }
        let first = try await waitForGeometry()
        let movedStart = start + 1
        let selection = NSRange(location: movedStart + caretInLine, length: 0)
        guard editor.applyReviewedReplacements([.init(range: 0..<0, text: "X")], in: initial,
                                               selection: selection, preserveViewport: true) else {
            throw CaptureError.editBoundary("edit above a measured line")
        }
        let moved = editor.document.snapshot()
        guard style(moved, start: movedStart, font: baseFont), editor.setSelection(selection) else {
            throw CaptureError.editBoundary("shifted font runs")
        }
        let reused = try await waitForGeometry()
        let rect = editor.firstRect(forCharacterRange: selection, actualRange: nil)
        guard first === reused, moved.matchesText("X" + original), editor.sourceSelection == selection,
              !rect.isEmpty, editor.characterIndex(for: NSPoint(x: rect.minX + 0.25, y: rect.midY)) == selection.location else {
            throw CaptureError.editBoundary("whole-line geometry reuse and source rebase")
        }
        let edit = movedStart..<(movedStart + 1)
        guard editor.applyReviewedReplacements([.init(range: edit, text: "z")], in: moved,
                                               selection: selection, preserveViewport: true) else {
            throw CaptureError.editBoundary("same-length edit in the measured line")
        }
        let changed = editor.document.snapshot()
        guard style(changed, start: movedStart, font: baseFont), editor.setSelection(selection) else {
            throw CaptureError.editBoundary("restyle edited line")
        }
        let remeasured = try await waitForGeometry(after: reused)
        guard style(changed, start: movedStart, font: widerFont) else {
            throw CaptureError.editBoundary("change the font without changing the source")
        }
        _ = try await waitForGeometry(after: remeasured)
        print("Reused AppKit's whole-line measurements after shifting the source and remeasured text and font changes.")
    }

    @MainActor private static func verifyWrapScrollReuse() async throws {
        // Exceed the whole-line shaping limit so there is no recent whole-line
        // measurement that can hide eviction of the installed wrap rows.
        let longLine = String(repeating: "alpha bravo café 🐝 delta echo ", count: 5_800)
        let text = longLine + "\r\n" + String(repeating: "Following source line.\r\n", count: 96)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        func waitForWrap(_ line: Int) async throws {
            let deadline = ContinuousClock.now + .seconds(10)
            while ContinuousClock.now < deadline {
                if editor.hasInstalledWrap(forSourceLine: line) { return }
                try await Task.sleep(for: .milliseconds(10))
            }
            throw CaptureError.editBoundary("measure oversized source line \(line)")
        }
        try await waitForWrap(0)
        let selection = editor.sourceSelection
        guard editor.hasInstalledWrap(forSourceLine: 0), let initial = editor.visibleSourceRows().first,
              initial.line == 0, editor.scroll(toLine: 1), editor.visibleSourceRows().first?.line == 1 else {
            throw CaptureError.editBoundary("scroll beyond the measured oversized line")
        }
        // Both moves run on the main actor without yielding to the wrap worker.
        guard editor.scroll(toLine: 0), editor.hasInstalledWrap(forSourceLine: 0),
              let returned = editor.visibleSourceRows().first, returned.line == 0, returned.height == initial.height,
              editor.sourceSelection == selection else {
            throw CaptureError.editBoundary("reuse the installed oversized line on a nearby scroll reversal")
        }
        guard editor.scroll(toLine: 40), editor.visibleSourceRows().first?.line == 40,
              !editor.hasInstalledWrap(forSourceLine: 0), editor.document.snapshot().matchesText(text) else {
            throw CaptureError.editBoundary("evict oversized visual rows beyond the wrap margin")
        }
        print("AppKit kept \(longLine.utf16.count) units of measured wrap across a nearby scroll reversal and evicted it after a distant jump.")

        let large = String(repeating: "alpha bravo café 🐝 delta echo ", count: 36_000)
        let pair = large + "\r\n" + large + "\r\n" + String(repeating: "Following source line.\r\n", count: 32)
        editor.synchronize(source: pair, selection: NSRange(location: 0, length: 0))
        guard editor.scroll(toLine: 0) else { throw CaptureError.editBoundary("open the first large source line") }
        try await waitForWrap(0)
        guard editor.scroll(toLine: 1) else { throw CaptureError.editBoundary("seek to the second large source line") }
        try await waitForWrap(1)
        guard !editor.hasInstalledWrap(forSourceLine: 0), editor.visibleSourceRows().first?.line == 1,
              editor.document.snapshot().matchesText(pair) else {
            throw CaptureError.editBoundary("give the visible oversized row priority over cached preceding rows")
        }
        print("AppKit measured the visible \(large.utf16.count)-unit row and retired its preceding peer under the wrap budget.")
    }

    @MainActor private static func verifyCodeContext() async throws {
        let repeated = String(repeating: "alpha,beta,", count: 7) + "🐝tail"
        for opener in ["/*", "\"\"\""] {
            // The unclosed token in one fence must leave the next fence alone.
            let text = [opener, repeated, "prose", "prepare()", repeated].joined(separator: "\r\n")
            let (window, surface) = try mount(text: text, rust: true)
            defer { window.orderOut(nil) }
            window.setContentSize(NSSize(width: 240, height: 270))
            surface.container.layoutSubtreeIfNeeded()
            guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
            let code = IndexSet([0, 1, 3, 4])
            func present() -> Bool {
                editor.present(source: editor.document.snapshot(), blocks: [], styles: [], codeLines: code)
            }
            guard present() else { throw CaptureError.editBoundary("present both code regions") }
            editor.wrapsSourceLines = true
            let original = editor.document.snapshot()
            guard !editor.hasInstalledWrap(forSourceLine: 1), editor.hasInstalledWrap(forSourceLine: 4),
                  original.matchesText(text) else { throw CaptureError.editBoundary("isolated fence and protected code row") }
            guard editor.applyReviewedReplacements([.init(range: 0..<opener.utf16.count, text: "ok")], in: original,
                                                    selection: NSRange(location: 0, length: 0), preserveViewport: true),
                  present(), editor.hasInstalledWrap(forSourceLine: 1),
                  editor.document.snapshot().matchesText("ok" + String(text.dropFirst(opener.count))) else {
                throw CaptureError.editBoundary("refresh code wrapping after editing the opener")
            }
        }
        for copies in [180, 4_900] {
            let prefix = "/*\r\n"
            let body = repeated + " */"
            let text = prefix + body + String(repeating: " call(first, second, third);", count: copies) + "\r\nend"
            let (window, surface) = try mount(text: text, rust: true)
            defer { window.orderOut(nil) }
            window.setContentSize(NSSize(width: 240, height: 270))
            surface.container.layoutSubtreeIfNeeded()
            guard let editor = surface.editor as? RustEditorView,
                  editor.present(source: editor.document.snapshot(), blocks: [], styles: [],
                                 codeLines: IndexSet(integersIn: 0..<3)) else { throw CaptureError.focus }
            editor.wrapsSourceLines = true
            try await renderSettledSingleLine(surface, line: 1)
            let start = prefix.utf16.count
            let first = editor.firstRect(forCharacterRange: NSRange(location: start, length: 0), actualRange: nil)
            let tail = editor.firstRect(forCharacterRange: NSRange(location: start + body.utf16.count - 1, length: 0),
                                        actualRange: nil)
            guard !first.isEmpty, !tail.isEmpty, first.midY == tail.midY,
                  editor.document.snapshot().matchesText(text) else {
                throw CaptureError.editBoundary("multiline token is atomic in the deferred code row")
            }
        }
        let paddingLines = 36_000
        let prefix = "/*\r\n" + String(repeating: "quoted, text.\r\n", count: paddingLines)
        let text = prefix + repeated + "\r\n*/\r\n" + repeated
        let protectedLine = 1 + paddingLines
        let ordinaryLine = protectedLine + 2
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        window.setContentSize(NSSize(width: 240, height: 270))
        surface.container.layoutSubtreeIfNeeded()
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        func present() -> Bool {
            editor.present(source: editor.document.snapshot(), blocks: [], styles: [],
                           codeLines: IndexSet(integersIn: 0..<(ordinaryLine + 1)))
        }
        let selection = NSRange(location: prefix.utf16.count + 8, length: 3)
        guard present(), editor.scroll(toLine: protectedLine), editor.setSelection(selection) else {
            throw CaptureError.editBoundary("mount large code region at the reader's selection")
        }
        editor.wrapsSourceLines = true
        guard !editor.hasLargeCodeWrapScope(forSourceLine: protectedLine),
              editor.visibleSourceRows().contains(where: { $0.line == protectedLine }),
              editor.hasInstalledWrap(forSourceLine: protectedLine) else {
            throw CaptureError.editBoundary("read the fallback while the background index is pending")
        }
        func waitForLargeScope() async throws {
            let deadline = ContinuousClock.now + .seconds(10)
            while ContinuousClock.now < deadline {
                if editor.hasLargeCodeWrapScope(forSourceLine: protectedLine) { return }
                try await Task.sleep(for: .milliseconds(5))
            }
            throw CaptureError.editBoundary("attach the background code index")
        }
        try await waitForLargeScope()
        guard !editor.hasInstalledWrap(forSourceLine: protectedLine),
              editor.hasInstalledWrap(forSourceLine: ordinaryLine), editor.sourceSelection == selection,
              editor.document.snapshot().matchesText(text) else {
            throw CaptureError.editBoundary("reflow the large region and preserve selection and CRLF")
        }
        let original = editor.document.snapshot()
        guard editor.applyReviewedReplacements([.init(range: 0..<2, text: "ok")], in: original,
                                               selection: selection, preserveViewport: true), present() else {
            throw CaptureError.editBoundary("edit the distant opener")
        }
        try await waitForLargeScope()
        guard editor.hasInstalledWrap(forSourceLine: protectedLine),
              editor.sourceSelection == selection,
              editor.document.snapshot().matchesText("ok" + String(text.dropFirst(2))) else {
            throw CaptureError.editBoundary("use the new lexical context after a distant edit")
        }
        print("AppKit wrapped code across authored lines, isolated code regions, and reflowed a large region from a background index.")
    }

    @MainActor fileprivate static func verifyWrapCache() async throws {
        let authored = "Amber blue green orange violet " + String(repeating: "plain prose ", count: 8)
        let continuation = "Grapes and plums " + String(repeating: "on another authored line ", count: 4)
        let text = String(repeating: authored + "\r\n" + continuation + "\r\n\r\n", count: 6_000)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let source = editor.document.snapshot()
        let paragraphs = (0..<6_000).map { (3 * $0)..<(3 * $0 + 2) }
        let indexed = await Task.detached { EditorProseIndex(source: source, paragraphs: paragraphs) }.value
        guard let indexed, let styles = EditorStyleIndex(source: source, spans: []),
              editor.present(blocks: [], styles: styles, palette: [], codeLines: IndexSet(integer: 4), proseIndex: indexed),
              editor.paragraphIndexEntryCount == paragraphs.count - 1,
              editor.present(blocks: [], styles: styles, palette: [], proseIndex: indexed),
              editor.paragraphIndexEntryCount == paragraphs.count,
              let second = source.line(1) else { throw CaptureError.editBoundary("paragraph fixture") }
        let start = second.lowerBound + 1
        let range = NSRange(location: start, length: 0)
        let frame = editor.firstRect(forCharacterRange: range, actualRange: nil)
        let point = NSPoint(x: frame.minX + 0.25, y: frame.midY)
        guard !frame.isEmpty, editor.characterIndex(for: point) == start else {
            throw CaptureError.editBoundary("initial wrapped hit after CRLF")
        }
        var peak = editor.wrapCacheEntryCount
        let jumps = Array(stride(from: 19, to: 5_900, by: 11))
        for block in jumps {
            guard editor.scroll(toLine: 3 * block), editor.visibleSourceRows().first?.line == 3 * block else {
                throw CaptureError.editBoundary("distant wrapped scroll at paragraph \(block)")
            }
            peak = max(peak, editor.wrapCacheEntryCount)
        }
        let height = editor.frame.height
        let current = editor.visibleSourceRows().first?.line
        guard !editor.firstRect(forCharacterRange: range, actualRange: nil).isEmpty,
              editor.visibleSourceRows().first?.line == current, editor.wrapCacheEntryCount <= peak else {
            throw CaptureError.editBoundary("offscreen geometry query grew or moved the cache")
        }
        guard peak < 100, editor.wrapMeasurementUnits <= 32_768,
              editor.scroll(toLine: 0), editor.frame.height == height,
              editor.firstRect(forCharacterRange: range, actualRange: nil) == frame,
              editor.characterIndex(for: point) == start else {
            throw CaptureError.editBoundary("rehydrated wrap geometry (peak \(peak))")
        }
        print("Revisited wrapped CRLF source after \(jumps.count) jumps through \(source.lineCount) logical lines; peak cache \(peak) entries.")

        let compact = String(repeating: String(repeating: "a\r\n", count: 12) + "\r\n", count: 300)
        editor.synchronize(source: compact, selection: NSRange(location: 0, length: 0))
        let compactRanges = (0..<300).map { (13 * $0)..<(13 * $0 + 12) }
        guard editor.present(source: editor.document.snapshot(), blocks: [], styles: [], proseParagraphs: compactRanges) else {
            throw CaptureError.editBoundary("compressed paragraph fixture")
        }
        let visible = editor.visibleSourceRows().map(\.line)
        let expected = visible.indices.map { ($0 / 2) * 13 + ($0.isMultiple(of: 2) ? 0 : 12) }
        guard visible.count >= 10, visible == expected else {
            throw CaptureError.editBoundary("hydrate viewport through compressed source rows")
        }
        print("Hydrated all \(visible.count) visible rows of the compressed paragraph fixture.")

        // Exercise limits in one authored paragraph. The oversized physical
        // line uses its own fallback and must neither absorb nor skip the suffix.
        let long = String(repeating: "a\r\n", count: 70)
            + String(repeating: "x", count: 9_000) + "\r\n"
            + String(repeating: "a\r\n", count: 70)
        editor.synchronize(source: long, selection: NSRange(location: 0, length: 0))
        let longSource = editor.document.snapshot()
        guard editor.present(source: longSource, blocks: [], styles: [], proseParagraphs: [0..<141]),
              editor.paragraphIndexEntryCount == 4 else {
            throw CaptureError.editBoundary("oversized paragraph fixture")
        }
        for line in [0, 64, 71, 135] {
            guard editor.scroll(toLine: line), let firstLine = longSource.line(line),
                  let nextLine = longSource.line(line + 1) else {
                throw CaptureError.editBoundary("jump to bounded prose group \(line)")
            }
            let firstFrame = editor.firstRect(forCharacterRange: NSRange(location: firstLine.lowerBound, length: 0), actualRange: nil)
            let nextFrame = editor.firstRect(forCharacterRange: NSRange(location: nextLine.lowerBound, length: 0), actualRange: nil)
            guard !firstFrame.isEmpty, !nextFrame.isEmpty, firstFrame.minY == nextFrame.minY,
                  nextFrame.minX > firstFrame.minX else {
                throw CaptureError.editBoundary("lost cross-line layout at bounded prose group \(line)")
            }
        }
        guard editor.wrapCacheEntryCount < 100, longSource.string(in: 0..<longSource.length) == long else {
            throw CaptureError.editBoundary("bounded prose groups changed source or grew the visible cache")
        }
        guard let longStyles = EditorStyleIndex(source: longSource, spans: []),
              let longIndex = EditorProseIndex(source: longSource, paragraphs: [0..<141]),
              let first = longSource.line(135), let second = longSource.line(136) else {
            throw CaptureError.editBoundary("split paragraph occupancy fixture")
        }
        func sharesRow() -> Bool {
            let a = editor.firstRect(forCharacterRange: NSRange(location: first.lowerBound, length: 0), actualRange: nil)
            let b = editor.firstRect(forCharacterRange: NSRange(location: second.lowerBound, length: 0), actualRange: nil)
            return !a.isEmpty && !b.isEmpty && a.minY == b.minY
        }
        let rich = EditorBlock(lines: 70..<71, height: 36, draw: { _ in })
        guard sharesRow(),
              editor.present(blocks: [rich], styles: longStyles, palette: [], proseIndex: longIndex),
              editor.paragraphIndexEntryCount == 0, editor.scroll(toLine: 135), !sharesRow(),
              editor.present(blocks: [], styles: longStyles, palette: [], proseIndex: longIndex),
              editor.scroll(toLine: 135), sharesRow() else {
            throw CaptureError.editBoundary("occupied paragraph retained a distant group")
        }
        print("Indexed a 141-line paragraph in four ranges and preserved cross-line layout around a 9,000-character source line.")

        let tall = String(repeating: "alpha beta gamma delta ", count: 340) + "tail\r\nfollowing\r\n"
        let tail = (tall as NSString).range(of: "tail")
        let caret = NSRange(location: tail.location, length: 0)
        editor.synchronize(source: tall, selection: NSRange(location: 0, length: 0))
        guard editor.setSelection(caret), let measured = editor.cachedWrapMeasurement(forSourceLine: 0) else {
            throw CaptureError.editBoundary("warm wrapped row geometry")
        }
        for width in [420, 300, 520] as [CGFloat] {
            window.setContentSize(NSSize(width: width, height: 270))
            surface.scroll.layoutSubtreeIfNeeded()
            guard editor.setSelection(caret), surface.scroll.contentView.bounds.minY > 1_000 else {
                throw CaptureError.editBoundary("scroll into a tall wrapped row")
            }
            let rect = editor.firstRect(forCharacterRange: caret, actualRange: nil)
            let point = NSPoint(x: rect.minX + 0.25, y: rect.midY)
            let visible = editor.accessibilityVisibleCharacterRange()
            guard !rect.isEmpty, NSLocationInRange(tail.location, visible),
                  editor.characterIndex(for: point) == tail.location,
                  editor.cachedWrapMeasurement(forSourceLine: 0) === measured,
                  editor.document.snapshot().matchesText(tall) else {
                throw CaptureError.editBoundary("source coordinates inside a resized wrap row")
            }
        }
        let changed = tall.replacingOccurrences(of: "alpha", with: "zebra")
        let oldProse = EditorProseIndex(source: editor.document.snapshot(), paragraphs: [0..<2])
        editor.synchronize(source: changed, selection: caret)
        let latest = editor.document.snapshot()
        guard let revised = editor.cachedWrapMeasurement(forSourceLine: 0), revised !== measured,
              let oldProse, let latestStyles = EditorStyleIndex(source: latest, spans: []),
              !editor.present(blocks: [], styles: latestStyles, palette: [], proseIndex: oldProse),
              latest.matchesText(changed) else {
            throw CaptureError.editBoundary("a source replacement reused obsolete wrapping data")
        }
        print("Reused glyph measurements across three resizes of a \(NSMaxRange(tail))-character line and verified the source geometry.")

        for code in [false, true] {
            let piece = code ? "render(entry.withTitle(\"café\"), next); " : "A narrow window can balance café and wind. "
            let repeats = code ? 8_192 : 2_048
            let leading = code ? "    " : ""
            let header = code ? "// Header\r\n" : ""
            let body = leading + String(repeating: piece, count: repeats)
            let text = header + body + "end\r\nfollowing\r\n"
            let pieceLength = piece.utf16.count
            let caret = NSRange(location: header.utf16.count + body.utf16.count - pieceLength, length: 0)
            editor.synchronize(source: text, selection: NSRange(location: 0, length: 0))
            let current = editor.document.snapshot()
            let styled = (0..<repeats).map { index in
                let start = header.utf16.count + leading.utf16.count + index * pieceLength
                return EditorStyleIndex.Span(range: start..<(start + 6), paletteIndex: index.isMultiple(of: 2) ? 1 : 0)
            }
            let emphasis = NSFont.monospacedSystemFont(ofSize: 23, weight: .semibold)
            let palette: [[NSAttributedString.Key: Any]] = [
                [.foregroundColor: NSColor.systemBlue], [.font: emphasis],
            ]
            guard let styles = EditorStyleIndex(source: current, spans: styled),
                  editor.present(blocks: [], styles: styles, palette: palette, codeLines: code ? IndexSet(integer: 1) : IndexSet()),
                  editor.setSelection(caret), !editor.firstRect(forCharacterRange: caret, actualRange: nil).isEmpty else {
                throw CaptureError.editBoundary("readable oversized line before wrap preparation")
            }
            let color = editor.accessibilityAttributedString(for: NSRange(location: caret.location, length: 1))?
                .attribute(.foregroundColor, at: 0, effectiveRange: nil) as? NSColor
            let font = editor.accessibilityAttributedString(for: NSRange(location: caret.location - pieceLength, length: 1))?
                .attribute(.font, at: 0, effectiveRange: nil) as? NSFont
            guard color == .systemBlue, font == emphasis else { throw CaptureError.editBoundary("long wrap retains the native styles") }
            var previousGeometry: AnyObject?
            for width in [520, 340] as [CGFloat] {
                window.setContentSize(NSSize(width: width, height: 270))
                surface.scroll.layoutSubtreeIfNeeded()
                let deadline = ContinuousClock.now + .seconds(4)
                func geometry() -> (rect: NSRect, viewport: NSRect) {
                    (editor.firstRect(forCharacterRange: caret, actualRange: nil),
                     window.convertToScreen(editor.convert(editor.visibleRect, to: nil)))
                }
                var placement = geometry()
                while (surface.scroll.contentView.bounds.minY < 1_000 || !placement.viewport.intersects(placement.rect)),
                      ContinuousClock.now < deadline {
                    try await Task.sleep(for: .milliseconds(10))
                    placement = geometry()
                }
                if !code {
                    guard let geometry = editor.cachedLongWrapGeometry(forSourceLine: 0),
                          previousGeometry == nil || previousGeometry === geometry else {
                        throw CaptureError.editBoundary("resizing reshaped the visible long prose line")
                    }
                    previousGeometry = geometry
                }
                let (rect, viewport) = placement
                let hit = editor.characterIndex(for: NSPoint(x: rect.minX + 0.25, y: rect.midY))
                guard surface.scroll.contentView.bounds.minY > 1_000, viewport.intersects(rect),
                      editor.sourceSelection == caret,
                      hit == caret.location,
                      current.matches(editor.document.snapshot()), current.matchesText(text) else {
                    throw CaptureError.editBoundary("oversized \(code ? "code" : "prose") wrap at width \(width), caret \(caret.location) at \(rect), hit \(hit), viewport \(viewport)")
                }
            }
            guard window.makeFirstResponder(editor), let history = editor.undoManager else { throw CaptureError.focus }
            history.groupsByEvent = false
            history.beginUndoGrouping()
            try sendKey(7, "x", [], to: window)
            history.endUndoGrouping()
            let edited = (text as NSString).replacingCharacters(in: caret, with: "x")
            guard editor.document.snapshot().matchesText(edited), editor.sourceSelection.location == caret.location + 1,
                  editor.cachedLongWrapGeometry(forSourceLine: 0) == nil,
                  !editor.firstRect(forCharacterRange: editor.sourceSelection, actualRange: nil).isEmpty,
                  history.canUndo else { throw CaptureError.editBoundary("editing while long wrap geometry refreshes") }
            history.undo()
            guard editor.document.snapshot().matchesText(text), editor.sourceSelection == caret else {
                throw CaptureError.editBoundary("long wrap edit undo")
            }
            print("Verified styled background \(code ? "code" : "prose") wrapping for \(body.utf16.count) source units, including resize, typing and undo.")
        }
        try await verifyLongInlineWrap()
        try await verifyLongUnbrokenProse()
    }

    @MainActor private static func verifyLongUnbrokenProse() async throws {
        let grapheme = "e\u{301}"
        let clusterCount = 250_000
        let text = String(repeating: grapheme, count: clusterCount) + " after\r\n"
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let caret = NSRange(location: 450_000, length: 0)
        guard editor.setSelection(caret), !editor.firstRect(forCharacterRange: caret, actualRange: nil).isEmpty else {
            throw CaptureError.editBoundary("read a long unbroken word while layout is pending")
        }
        let deadline = ContinuousClock.now + .seconds(4)
        while editor.visibleRect.minY < 1_000, ContinuousClock.now < deadline {
            try await Task.sleep(for: .milliseconds(10))
        }
        let rect = editor.firstRect(forCharacterRange: caret, actualRange: nil)
        let viewport = window.convertToScreen(editor.convert(editor.visibleRect, to: nil))
        let point = NSPoint(x: rect.minX + 0.25, y: rect.midY)
        guard editor.visibleRect.minY > 1_000, viewport.intersects(rect), editor.characterIndex(for: point) == caret.location,
              editor.accessibilityRange(for: caret.location) == NSRange(location: caret.location, length: grapheme.utf16.count),
              editor.sourceSelection == caret, editor.document.snapshot().matchesText(text) else {
            throw CaptureError.editBoundary("deep caret and complete grapheme in an emergency-wrapped word")
        }
        for offset in [32_766, 32_768, 65_534, 65_536, 131_072] {
            guard !editor.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil).isEmpty,
                  editor.accessibilityRange(for: offset) == NSRange(location: offset, length: 2) else {
                throw CaptureError.editBoundary("source geometry near a long-prose window boundary at \(offset)")
            }
        }
        print("Wrapped a \(clusterCount)-grapheme word and verified the deep caret and complete combining sequence.")
    }

    @MainActor private static func verifyLongInlineWrap() async throws {
        let prefix = String(repeating: "Amber green violet and blue. ", count: 9_600)
        let literal = "$x+y$"
        let source = prefix + literal + " following text continues here.\r\nA separate line.\r\n"
        let offset = prefix.utf16.count
        let following = NSRange(location: offset + literal.utf16.count + 1, length: 0)
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let snapshot = editor.document.snapshot()
        let equation = NSView()
        var measurements: [@MainActor (CGSize) -> Void] = []
        let attachment = EditorInlineView(line: 0, range: offset..<(offset + literal.utf16.count), id: "long-equation") { report in
            measurements.append(report)
            return equation
        }
        func wait(_ stage: String, until ready: () -> Bool) async throws {
            let deadline = ContinuousClock.now + .seconds(4)
            while !ready(), ContinuousClock.now < deadline { try await Task.sleep(for: .milliseconds(10)) }
            guard ready() else { throw CaptureError.editBoundary(stage) }
        }
        func geometry(_ selection: NSRange) -> NSRect {
            let rect = editor.firstRect(forCharacterRange: selection, actualRange: nil)
            return rect.isEmpty ? .zero : editor.convert(window.convertFromScreen(rect), from: nil)
        }
        editor.wrapsSourceLines = true
        guard editor.present(source: snapshot, blocks: [], styles: [], inlineViews: [attachment]),
              editor.setSelection(following), !geometry(following).isEmpty else {
            throw CaptureError.editBoundary("long inline equation before background layout")
        }
        try await wait("mount an equation on a wrapped long line") {
            editor.visibleRect.minY > 1_000 && equation.superview === editor && equation.alphaValue == 0
        }
        guard let retired = measurements.last else { throw CaptureError.editBoundary("long equation measurement callback") }
        retired(CGSize(width: 480, height: 12))
        try await wait("resize the long equation and wrap following text") {
            let rect = geometry(following)
            return equation.alphaValue == 1 && equation.frame.width == 480
                && equation.frame.maxX <= editor.visibleRect.maxX && editor.visibleRect.contains(rect)
                && (rect.minY > equation.frame.minY || rect.minX >= equation.frame.maxX - 1)
        }
        let selectedLiteral = NSRange(location: offset + 2, length: 1)
        guard editor.setSelection(selectedLiteral) else { throw CaptureError.editBoundary("reveal the long equation source") }
        try await wait("show the literal equation inside the long line") {
            equation.superview == nil && editor.visibleRect.contains(geometry(selectedLiteral))
        }
        retired(CGSize(width: 210, height: 12))
        guard editor.setSelection(following) else { throw CaptureError.editBoundary("return to the rendered long equation") }
        try await wait("remount at the current width after a delayed native measurement") {
            measurements.count > 1 && equation.superview === editor && equation.frame.width == 480
                && editor.visibleRect.contains(geometry(following))
        }
        guard snapshot.matches(editor.document.snapshot()), snapshot.matchesText(source), editor.sourceSelection == following,
              editor.undoManager?.canUndo == false else { throw CaptureError.editBoundary("long equation layout preserves source and history") }
        print("Wrapped an inline equation in a \(source.utf16.count)-unit document and verified delayed sizing, literal reveal and remount.")
    }

    @MainActor fileprivate static func verifyWrappedComposition(in folder: URL) async throws {
        let prose = String(repeating: "one two three four five ", count: 6)
        let inline = "start $x+y$ end"
        let source = prose + "\n" + inline + "\n| A |\n|---|\nfollowing row\n"
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let base = editor.document.snapshot()
        guard let inlineLine = base.line(1) else { throw CaptureError.editBoundary("inline fixture range") }
        let equationStart = inlineLine.lowerBound + 6
        let equation = NSView(), table = NSView()
        equation.wantsLayer = true
        equation.layer?.backgroundColor = NSColor.systemBlue.cgColor
        table.wantsLayer = true
        table.layer?.backgroundColor = NSColor.systemTeal.cgColor
        let block = EditorBlock(lines: 2..<4, height: 28, viewID: "composition-table") { table }
        var reportEquationSize: (@MainActor (CGSize) -> Void)?
        let widget = EditorInlineView(line: 1, range: equationStart..<(equationStart + 5), id: "composition-equation") { report in
            reportEquationSize = report
            report(NSSize(width: 35, height: 12))
            return equation
        }
        let styles = [EditorSpan(range: inlineLine, attributes: [.foregroundColor: NSColor.systemPurple])]
        guard editor.present(source: base, blocks: [block], styles: styles, inlineViews: [widget]) else {
            throw CaptureError.editBoundary("install rich composition fixture")
        }
        for _ in 0..<40 where equation.frame.width != 35 || equation.alphaValue != 1 {
            try await Task.sleep(for: .milliseconds(10))
        }
        guard table.superview === editor, equation.superview === editor, equation.frame.width == 35 else {
            throw CaptureError.editBoundary("mounted composition fixtures")
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let tableFrame = table.frame, equationFrame = equation.frame
        let defaultRange = NSRange(location: NSNotFound, length: 0)
        let insertion = prose.utf16.count - 5
        editor.setCaret(insertion)
        let initial = editor.firstRect(forCharacterRange: NSRange(location: insertion, length: 0), actualRange: nil)
        let mark = "候補 " + String(repeating: "compose ", count: 12) + "候補"
        editor.setMarkedText(mark, selectedRange: NSRange(location: mark.utf16.count, length: 0), replacementRange: defaultRange)
        var actual = NSRange()
        let first = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: &actual)
        let caret = editor.firstRect(forCharacterRange: editor.selectedRange(), actualRange: nil)
        let hit = editor.characterIndex(for: NSPoint(x: first.minX + 0.25, y: first.midY))
        let firstInEditor = editor.convert(window.convertFromScreen(first), from: nil)
        guard !first.isEmpty, !caret.isEmpty, firstInEditor.minY > 0,
              first.midY >= caret.midY, caret.midY < initial.midY,
              actual.location == insertion, 0 < actual.length, actual.length < mark.utf16.count,
              hit == insertion, table.superview === editor, table.frame.minY > tableFrame.minY,
              equation.superview === editor, equation.frame.minY > equationFrame.minY,
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("wrapped mark geometry, pointer and following rich rows")
        }
        _ = try record("wrapped-mark", surface: surface, in: folder)
        editor.cancelOperation(nil)
        guard table.frame == tableFrame, equation.frame == equationFrame, surface.readState().0 == source else {
            throw CaptureError.editBoundary("restore the rich geometry after canceling a wrapped mark")
        }

        editor.setCaret(equationStart)
        editor.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: defaultRange)
        let beforeEquation = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: nil)
        let markInEditor = editor.convert(window.convertFromScreen(beforeEquation), from: nil)
        guard equation.superview === editor, equation.frame.minX > equationFrame.minX,
              equation.frame.size == equationFrame.size, table.frame == tableFrame,
              !beforeEquation.isEmpty, markInEditor.maxX <= equation.frame.minX + 1,
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("inline widget survives a marked insertion before it")
        }
        _ = try record("inline-mark", surface: surface, in: folder)
        editor.cancelOperation(nil)
        guard equation.superview === editor, equation.frame == equationFrame, surface.readState().0 == source else {
            throw CaptureError.editBoundary("restore inline geometry without unmounting the equation")
        }

        let multilineStart = prose.utf16.count - 5
        let endingBeforeMath = inlineLine.lowerBound + 2
        let markAcrossLines = "候補\n組版\n返"
        let replaced = NSRange(location: multilineStart, length: endingBeforeMath - multilineStart)
        guard editor.setSelection(replaced) else { throw CaptureError.editBoundary("select across authored lines") }
        editor.setMarkedText(markAcrossLines, selectedRange: NSRange(location: markAcrossLines.utf16.count, length: 0),
                             replacementRange: defaultRange)
        let markStart = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: &actual)
        let middle = multilineStart + "候補\n".utf16.count
        let middleRect = editor.firstRect(forCharacterRange: NSRange(location: middle, length: 1), actualRange: nil)
        let markEnd = editor.firstRect(forCharacterRange: editor.selectedRange(), actualRange: nil)
        let middleHit = editor.characterIndex(for: NSPoint(x: middleRect.minX + 0.25, y: middleRect.midY))
        guard editor.isComposingText, !markStart.isEmpty, !middleRect.isEmpty, !markEnd.isEmpty,
              actual == NSRange(location: multilineStart, length: 2), middleHit == middle,
              markStart.minY > middleRect.minY, middleRect.minY > markEnd.minY,
              table.superview === editor, table.frame.minY > tableFrame.minY,
              equation.superview === editor, equation.frame.minY > equationFrame.minY,
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("replace authored lines while retaining following rich content")
        }
        _ = try record("multiline-mark", surface: surface, in: folder)
        editor.cancelOperation(nil)
        guard table.frame == tableFrame, equation.frame == equationFrame, surface.readState().0 == source else {
            throw CaptureError.editBoundary("restore rich frames after canceling a multiline mark")
        }

        editor.wrapsSourceLines = false
        guard let tableSource = base.line(2), let following = base.line(4),
              editor.setSelection(NSRange(location: tableSource.lowerBound + 2, length: following.lowerBound - tableSource.lowerBound - 2)) else {
            throw CaptureError.editBoundary("select across part of a projected table")
        }
        let tableWithoutWrap = table.frame
        editor.setMarkedText("表\n行", selectedRange: NSRange(location: 3, length: 0), replacementRange: defaultRange)
        let tableMark = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: nil)
        guard table.superview == nil, equation.superview === editor, !tableMark.isEmpty,
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("expose draft text over an intersected table")
        }
        _ = try record("mark-over-table", surface: surface, in: folder)
        editor.cancelOperation(nil)
        guard table.superview === editor, table.frame == tableWithoutWrap, surface.readState().0 == source else {
            throw CaptureError.editBoundary("return the projected table after canceling the mark")
        }
        print("Verified wrapped and multiline marked text, candidate hit testing and retained rich views.")

        editor.setCaret(0)
        editor.wrapsSourceLines = true
        guard editor.present(source: base, blocks: [block], styles: styles, inlineViews: [widget], proseParagraphs: [0..<2]),
              let measured = editor.cachedWrapMeasurement(forParagraphStartingAt: 0) else {
            throw CaptureError.editBoundary("prepare a wrapped equation measurement")
        }
        for width in [460, 530] as [CGFloat] {
            window.setContentSize(NSSize(width: width, height: 270))
            surface.scroll.layoutSubtreeIfNeeded()
            guard editor.cachedWrapMeasurement(forParagraphStartingAt: 0) === measured,
                  equation.superview === editor, equation.frame.width == 35 else {
                throw CaptureError.editBoundary("reuse the inline equation measurement on resize")
            }
        }
        guard let reportEquationSize else { throw CaptureError.editBoundary("capture native equation sizing callback") }
        reportEquationSize(NSSize(width: 90, height: 12))
        for _ in 0..<40 where equation.frame.width != 90 {
            try await Task.sleep(for: .milliseconds(10))
        }
        guard let resized = editor.cachedWrapMeasurement(forParagraphStartingAt: 0), resized !== measured,
              equation.superview === editor, equation.frame.width == 90 else {
            throw CaptureError.editBoundary("remeasure after a native equation width change")
        }
        editor.setCaret(equationStart + 1)
        guard let revealed = editor.cachedWrapMeasurement(forParagraphStartingAt: 0), revealed !== resized,
              equation.superview == nil, base.matches(editor.document.snapshot()) else {
            throw CaptureError.editBoundary("remeasure when the caret reveals literal equation source")
        }
        print("Reused equation measurements during resize and reshaped the paragraph after a native size change and source reveal.")
        try await verifyFoldedProseComposition(in: folder)
    }

    @MainActor private static func verifyFoldedProseComposition(in folder: URL) async throws {
        let source = "First row\r\nSecond row\nThird $x$ here\r\n\r\nFollowing."
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let base = editor.document.snapshot()
        guard let second = base.line(1), let third = base.line(2) else {
            throw CaptureError.editBoundary("folded composition fixture ranges")
        }
        let equation = NSView()
        equation.wantsLayer = true
        equation.layer?.backgroundColor = NSColor.systemBlue.cgColor
        let start = third.lowerBound + "Third ".utf16.count
        let widget = EditorInlineView(line: 2, range: start..<(start + 3), id: "folded-equation") { report in
            report(NSSize(width: 35, height: 12))
            return equation
        }
        guard editor.present(source: base, blocks: [], styles: [], inlineViews: [widget], proseParagraphs: [0..<3]) else {
            throw CaptureError.editBoundary("mount folded paragraph with equation")
        }
        for _ in 0..<40 where equation.alphaValue != 1 || equation.frame.width != 35 {
            try await Task.sleep(for: .milliseconds(10))
        }
        let original = equation.frame
        let insertion = second.lowerBound + "Second ".utf16.count
        let choice = "候補"
        let defaultRange = NSRange(location: NSNotFound, length: 0)
        editor.setCaret(insertion)
        editor.setMarkedText(choice, selectedRange: NSRange(location: choice.utf16.count, length: 0), replacementRange: defaultRange)
        let first = editor.firstRect(forCharacterRange: NSRange(location: 0, length: 0), actualRange: nil)
        let mark = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: nil)
        let hit = editor.characterIndex(for: NSPoint(x: mark.minX + 0.25, y: mark.midY))
        guard !first.isEmpty, !mark.isEmpty, first.minY == mark.minY, mark.minX > first.minX,
              hit == insertion, base.matches(editor.document.snapshot()),
              editor.accessibilityVisibleCharacterRange().length == base.length + choice.utf16.count,
              equation.superview === editor, equation.frame.minX > original.minX, equation.frame.minY == original.minY else {
            throw CaptureError.editBoundary("folded composition geometry, accessibility and following equation")
        }
        _ = try record("folded-prose-mark", surface: surface, in: folder)

        let long = String(repeating: "候補 ", count: 45)
        editor.setMarkedText(long, selectedRange: NSRange(location: long.utf16.count, length: 0), replacementRange: defaultRange)
        let caret = editor.firstRect(forCharacterRange: editor.selectedRange(), actualRange: nil)
        guard !caret.isEmpty, caret.minY < first.minY,
              equation.superview === editor, equation.frame.minY > original.minY,
              base.matches(editor.document.snapshot()) else {
            throw CaptureError.editBoundary("folded candidate spanning visual rows")
        }
        editor.cancelOperation(nil)
        guard equation.superview === editor, equation.frame == original, base.matches(editor.document.snapshot()) else {
            throw CaptureError.editBoundary("restore the folded equation after canceling a mark")
        }
        print("Kept folded prose, candidate geometry and the mounted equation across marked-text updates.")
    }
}
#endif
</host:copy>

Query the text-area selectors on mounted AppKit and Rust views. Compare UTF-16
text, line and glyph ranges, selection and screen rectangles, then exercise the
Rust editor's write guard and undo. Pan an oversized line and ask for the
visible range and word geometry without requesting the entire value.

<host:copy id="editor-appkit-accessibility-witness">
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor fileprivate static func verifyAccessibility() throws {
        let source = "a 🐝\r\ne\u{301} test\nlast\n"
        let (nativeWindow, reference) = try mount(text: source, rust: false)
        defer { nativeWindow.orderOut(nil) }
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let native = reference.editor as? NSTextView, let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        _ = try render(reference)
        _ = try render(surface)
        let emoji = NSRange(location: 2, length: 2)
        native.setSelectedRange(emoji)
        editor.setAccessibilitySelectedTextRange(emoji)
        guard editor.isAccessibilityElement(), editor.accessibilityRole() == native.accessibilityRole(),
              editor.accessibilityValue() as? String == native.accessibilityValue() as? String,
              editor.accessibilityNumberOfCharacters() == native.accessibilityNumberOfCharacters(),
              editor.accessibilitySelectedTextRange() == native.accessibilitySelectedTextRange(),
              editor.accessibilityInsertionPointLineNumber() == native.accessibilityInsertionPointLineNumber(),
              editor.accessibilitySelectedText() == native.accessibilitySelectedText(),
              editor.accessibilityVisibleCharacterRange() == NSRange(location: 0, length: source.utf16.count) else {
            throw CaptureError.editBoundary("text area, value and selection accessible to AppKit")
        }
        for offset in [0, 2, 3, 4, 5, 6, 7, 8, source.utf16.count] {
            guard editor.accessibilityLine(for: offset) == native.accessibilityLine(for: offset),
                  editor.accessibilityRange(for: offset) == native.accessibilityRange(for: offset) else {
                throw CaptureError.editBoundary("line and glyph range at \(offset) (Rust \(editor.accessibilityRange(for: offset)), native \(native.accessibilityRange(for: offset)))")
            }
        }
        for line in 0...4 where editor.accessibilityRange(forLine: line) != native.accessibilityRange(forLine: line) {
            throw CaptureError.editBoundary("range for authored line \(line)")
        }
        for range in [emoji, NSRange(location: 4, length: 2), NSRange(location: 1, length: 9)] {
            let screen = editor.accessibilityFrame(for: range)
            let rect = editor.convert(window.convertFromScreen(screen), from: nil)
            let stockFrame = native.accessibilityFrame(for: range)
            let stock = native.convert(nativeWindow.convertFromScreen(stockFrame), from: nil)
            guard abs(rect.minX - stock.minX) < 0.5, abs(rect.minY - stock.minY) < 0.5,
                  abs(rect.width - stock.width) < 0.5, abs(rect.height - stock.height) < 0.5,
                  editor.accessibilityString(for: range) == native.accessibilityString(for: range),
                  editor.accessibilityAttributedString(for: range)?.string == native.accessibilityString(for: range) else {
                throw CaptureError.editBoundary("accessible frame for \(range) (Rust \(rect), native \(stock))")
            }
        }
        let screen = editor.accessibilityFrame(for: emoji)
        guard editor.accessibilityRange(for: NSPoint(x: screen.midX, y: screen.midY)) == emoji else {
            throw CaptureError.editBoundary("accessible point on an emoji glyph")
        }
        editor.setAccessibilityFocused(false)
        guard window.firstResponder !== editor else { throw CaptureError.focus }
        editor.setAccessibilityFocused(true)
        guard window.firstResponder === editor else { throw CaptureError.focus }

        let valueSetter = #selector(NSView.setAccessibilityValue(_:))
        let textSetter = #selector(NSView.setAccessibilitySelectedText(_:))
        let selectionSetter = #selector(NSView.setAccessibilitySelectedTextRange(_:))
        editor.isEditable = false
        editor.setAccessibilitySelectedTextRange(NSRange(location: 6, length: 2))
        editor.setAccessibilitySelectedText("refused")
        editor.setAccessibilityValue("refused")
        guard !editor.isAccessibilitySelectorAllowed(valueSetter), !editor.isAccessibilitySelectorAllowed(textSetter),
              editor.isAccessibilitySelectorAllowed(selectionSetter), editor.accessibilitySelectedText() == "e\u{301}",
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("read-only accessible selection and write refusal")
        }
        editor.isEditable = true
        editor.setAccessibilitySelectedTextRange(emoji)
        editor.setAccessibilitySelectedTextRange(NSRange(location: 3, length: 0))
        guard editor.accessibilitySelectedTextRange() == emoji else { throw CaptureError.editBoundary("refuse a split-surrogate accessibility selection") }
        let history = UndoManager()
        history.groupsByEvent = false
        editor.documentUndoManager = history
        history.beginUndoGrouping()
        editor.setAccessibilitySelectedText("X")
        history.endUndoGrouping()
        guard editor.isAccessibilitySelectorAllowed(valueSetter), editor.isAccessibilitySelectorAllowed(textSetter),
              surface.readState().0 == "a X\r\ne\u{301} test\nlast\n", history.canUndo else {
            throw CaptureError.editBoundary("editable accessibility replacement uses source and undo")
        }
        history.undo()
        guard surface.readState().0.utf8.elementsEqual(source.utf8), editor.accessibilitySelectedTextRange() == emoji else {
            throw CaptureError.editBoundary("undo accessible edit restores bytes and selection")
        }
        editor.setMarkedText("仮", selectedRange: .init(location: 1, length: 0), replacementRange: .init(location: NSNotFound, length: 0))
        editor.setAccessibilityValue("refused during composition")
        guard editor.accessibilityValue() as? String == "a 仮\r\ne\u{301} test\nlast\n", surface.readState().0 == source,
              !editor.isAccessibilitySelectorAllowed(valueSetter) else {
            throw CaptureError.editBoundary("accessible draft stays local during composition")
        }
        editor.cancelOperation(nil)

        let prefix = String(repeating: "ab", count: 450_000)
        let long = prefix + " 🐝\r\n"
        editor.synchronize(source: long, selection: NSRange(location: 0, length: 0))
        let far = NSRange(location: prefix.utf16.count + 1, length: 2)
        editor.setAccessibilitySelectedTextRange(far)
        let visible = editor.accessibilityVisibleCharacterRange()
        guard editor.accessibilityNumberOfCharacters() == long.utf16.count,
              editor.accessibilityRange(forLine: 0).length == long.utf16.count,
              editor.accessibilitySelectedText() == "🐝", editor.accessibilityString(for: far) == "🐝",
              visible.location > 899_000, visible.length < 512, !editor.accessibilityFrame(for: far).isEmpty else {
            throw CaptureError.editBoundary("bounded visible accessibility range after horizontal navigation")
        }
        editor.wrapsSourceLines = true
        let paragraph = String(repeating: "alpha beta gamma ", count: 25) + "tail\n"
        editor.synchronize(source: paragraph, selection: NSRange(location: 0, length: 0))
        let tail = NSRange(location: paragraph.utf16.count - 5, length: 4)
        editor.setAccessibilitySelectedTextRanges([NSValue(range: tail)])
        editor.setAccessibilitySelectedTextRanges([NSNumber(value: 1)])
        let first = editor.accessibilityFrame(for: NSRange(location: 0, length: 5))
        let continuation = editor.accessibilityFrame(for: tail)
        guard editor.accessibilitySelectedTextRange() == tail, !first.isEmpty, !continuation.isEmpty,
              continuation.minY < first.minY, editor.accessibilityLine(for: tail.location) == 0,
              editor.accessibilitySelectedText() == "tail" else {
            throw CaptureError.editBoundary("soft-wrap accessibility bounds and authored-line navigation")
        }
        print("Matched AppKit text-area selectors, verified guarded accessibility edits and queried the visible tail of a 900005-unit row.")
    }
}
#endif
</host:copy>

Mount two SwiftUI editors over separate replicas. Hold both local changes until
both peers have edited. Then verify the same exact source on each peer, preserve
the translated native caret and draw the other peer's relative position.
An absolute native undo entry cannot survive a remote change safely, so verify
that merging remote text retires it and that duplicate packets do not echo.

To test automatic recovery, route one replica through a controllable proxy.
Withhold its initial upgrade and wait for an offline transition before admission.
Then stop forwarding frames on the admitted socket while leaving it open. Both
peers edit once the client detects the stall, and the proxy releases new
connections so the room can merge both edits in the same mounted editor.

<host:copy id="editor-appkit-collaboration-witness">
#if HICKORY_EDITOR_COLLABORATION
extension AppKitReference {
    @MainActor private static func mountRoom(_ surface: RustEditorSurface) -> NSWindow {
        let window = NSWindow(contentRect: NSRect(x: 80, y: 80, width: 560, height: 220),
                              styleMask: [.titled], backing: .buffered, defer: false)
        let host = NSHostingView(rootView: RustEditor(surface: surface))
        host.sizingOptions = []
        window.contentView = host
        window.orderFront(nil)
        host.layoutSubtreeIfNeeded()
        return window
    }

    @MainActor fileprivate static func verifyRoom(_ endpoint: URL, in directory: URL, interrupting proxy: URL?) async throws {
        _ = NSApplication.shared
        NSApp.setActivationPolicy(.accessory)
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: false)
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        let seed = "one 😀\r\nsecond line\r\n"
        let stale = seed.replacingOccurrences(of: "\r\n", with: "\n")
        let replicaA = RustEditorReplica(), replicaB = RustEditorReplica()
        guard let surfaceA = RustEditorSurface(replica: replicaA, savedPreview: seed, font: font),
              let staleSurface = RustEditorSurface(replica: RustEditorReplica(), savedPreview: stale, font: font) else {
            throw CaptureError.editBoundary("open mounted saved previews")
        }
        let surfaceB = RustEditorSurface(replica: replicaB, font: font)
        let windowA = mountRoom(surfaceA), windowB = mountRoom(surfaceB), staleWindow = mountRoom(staleSurface)
        defer { windowA.orderOut(nil); windowB.orderOut(nil); staleWindow.orderOut(nil) }
        let selection = NSRange(location: 1, length: 3)
        guard surfaceA.editor.setSelection(selection, reveal: false),
              let roomA = RustEditorRoom(surface: surfaceA, endpoint: endpoint),
              let roomB = RustEditorRoom(surface: surfaceB, endpoint: proxy ?? endpoint),
              let staleRoom = RustEditorRoom(surface: staleSurface, endpoint: endpoint) else {
            throw CaptureError.editBoundary("open live room")
        }
        let a = surfaceA.editor, b = surfaceB.editor
        var observedOffline = false
        roomB.didChangeState = { if $0 == .offline { observedOffline = true } }
        func source(_ editor: RustEditorView) -> String {
            let snapshot = editor.document.snapshot()
            return snapshot.string(in: 0..<snapshot.length) ?? ""
        }
        func waitFor(_ stage: String, _ predicate: () -> Bool) async throws {
            let deadline = ContinuousClock.now.advanced(by: .seconds(proxy == nil ? 8 : 25))
            while !predicate() {
                guard ContinuousClock.now < deadline, roomA.state != .failed, roomB.state != .failed else {
                    throw CaptureError.editBoundary("room \(stage); A \(roomA.state), B \(roomB.state)")
                }
                try await Task.sleep(for: .milliseconds(25))
            }
        }
        a.insertText("refused")
        b.insertText("refused")
        guard source(a) == seed, source(b).isEmpty else { throw CaptureError.editBoundary("initial room authority") }
        try await waitFor("seed") { roomA.state == .synced && roomB.state == .synced && source(a) == seed && source(b) == seed }
        if proxy != nil, !observedOffline { throw CaptureError.editBoundary("initial stall was not detected") }
        try await waitFor("stale preview refusal") { staleRoom.state == .failed }
        staleSurface.editor.insertText("refused")
        guard source(staleSurface.editor) == stale, a.sourceSelection == selection,
              b.sourceSelection.location == 0 else { throw CaptureError.editBoundary("preview bytes and selection") }
        guard surfaceA.scroll.window === windowA, surfaceA.scroll.documentView === a else { throw CaptureError.editBoundary("preview replaced its mounted surface") }
        await staleRoom.close()
        b.setCaret(seed.utf16.count - 2)
        try await waitFor("peer caret") { a.peerCaretOffset(clientID: replicaB.clientID) == seed.utf16.count - 2 }
        if proxy == nil {
            roomB.suspend()
        } else {
            try Data().write(to: directory.appendingPathComponent("stall-synced"))
            try await waitFor("stalled socket detection") { roomB.state == .offline }
        }
        a.setCaret(0)
        a.insertText("!")
        b.insertText("?")
        guard source(a) == "!one 😀\r\nsecond line\r\n", source(b) == "one 😀\r\nsecond line?\r\n" else {
            throw CaptureError.editBoundary("independent edits while disconnected")
        }
        if proxy == nil {
            roomB.resume()
        } else {
            try Data().write(to: directory.appendingPathComponent("resume-transport"))
        }
        let merged = "!one 😀\r\nsecond line?\r\n"
        try await waitFor("catch-up") { roomB.state == .synced && source(a) == merged && source(b) == merged }
        guard surfaceB.scroll.window === windowB, surfaceB.scroll.documentView === b else {
            throw CaptureError.editBoundary("recovery replaced the mounted surface")
        }
        try await waitFor("translated peer caret") { a.peerCaretOffset(clientID: replicaB.clientID) == merged.utf16.count - 2 }
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        let original = merged as NSString
        let emoji = original.range(of: "😀")
        let destination = original.range(of: "second").location + 2
        let sender = try TextDropWitness.stageMove(in: a, range: emoji, offset: destination, board: board)
        let moved = (original.replacingCharacters(in: emoji, with: "") as NSString)
            .replacingCharacters(in: NSRange(location: destination - emoji.length, length: 0), with: "😀")
        guard a.performDragOperation(sender) else { throw CaptureError.editBoundary("move text through room") }
        try await waitFor("text move reaches peer") { source(a) == moved && source(b) == moved }
        guard a.replayUndo(redo: false) else { throw CaptureError.editBoundary("undo room move") }
        try await waitFor("move Undo reaches peer") { source(a) == merged && source(b) == merged }
        await roomB.close()
        try await waitFor("presence departure") { a.peerCaretOffset(clientID: replicaB.clientID) == nil }
        await roomA.close()
        try Data(merged.utf8).write(to: directory.appendingPathComponent("converged-source.txt"))
        print("Verified saved-preview admission, stale refusal, offline merge, relative carets, text move and Undo, and departure.")
    }
</host:copy>

In the browser-driven witness, move the native caret after joining so the
browser can wait for a visible signal from the mounted editor. Resolve the
browser caret after its edit, send an AppKit key event and wait for the
browser's reply before capturing the native source bytes.

<host:copy id="editor-appkit-browser-peer">
    @MainActor fileprivate static func verifyBrowserPeer(_ endpoint: URL, client: UInt32, in directory: URL) async throws {
        _ = NSApplication.shared
        NSApp.setActivationPolicy(.accessory)
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: false)
        let surface = RustEditorSurface(replica: RustEditorReplica(), font: .monospacedSystemFont(ofSize: 14, weight: .regular))
        let window = mountRoom(surface)
        defer { window.orderOut(nil) }
        let editor = surface.editor
        guard window.makeFirstResponder(editor), window.firstResponder === editor else { throw CaptureError.focus }
        guard let room = RustEditorRoom(surface: surface, endpoint: endpoint) else {
            throw CaptureError.editBoundary("open browser peer room")
        }
        func source() -> String {
            let snapshot = editor.document.snapshot()
            return snapshot.string(in: 0..<snapshot.length) ?? ""
        }
        func waitFor(_ stage: String, _ predicate: () -> Bool) async throws {
            let deadline = ContinuousClock.now.advanced(by: .seconds(8))
            while !predicate() {
                guard ContinuousClock.now < deadline, room.state != .failed else {
                    throw CaptureError.editBoundary("browser peer \(stage); room \(room.state)")
                }
                try await Task.sleep(for: .milliseconds(25))
            }
        }
        let seed = "one 😀\r\nsecond line\r\n"
        try await waitFor("seed") { room.state == .synced && source() == seed }
        editor.setCaret(4)
        let browserEdit = "one 😀\r\nsecond lineb\r\n"
        try await waitFor("browser edit and caret") {
            source() == browserEdit && editor.peerCaretOffset(clientID: client) == browserEdit.utf16.count - 2
        }
        editor.setCaret(0)
        try sendKey(7, "x", [], to: window)
        guard source() == "x" + browserEdit else { throw CaptureError.editBoundary("native key in browser peer room") }
        let merged = "xone 😀\r\nsecond lineby\r\n"
        try await waitFor("browser reply") { source() == merged }
        await room.close()
        try Data(source().utf8).write(to: directory.appendingPathComponent("converged-source.txt"))
    }
</host:copy>

Check the mounted editor with two independent replicas before adding a socket.
After a peer edit, send Undo and Redo through AppKit. Replay publishes only the
local transaction and leaves the other actor's text in both editors.

<host:copy id="editor-appkit-in-process-peers">

    @MainActor fileprivate static func verifyCollaboration(in directory: URL) throws {
        _ = NSApplication.shared
        NSApp.setActivationPolicy(.accessory)
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: false)
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        let first = RustEditorReplica(clientID: 4_000_000_011), second = RustEditorReplica(clientID: 4_000_000_019)
        func mountReplica(_ replica: RustEditorReplica) -> (NSWindow, Surface, RustEditorView) {
            let surface = RustEditorSurface(replica: replica, font: font)
            let editor = surface.editor
            editor.documentUndoManager = UndoManager()
            let hosted = NSHostingView(rootView: RustEditor(surface: surface))
            hosted.sizingOptions = []
            let window = NSWindow(contentRect: NSRect(x: 80, y: 80, width: 560, height: 220),
                                  styleMask: [.titled], backing: .buffered, defer: false)
            window.appearance = NSAppearance(named: .aqua)
            window.contentView = hosted
            window.orderFront(nil)
            hosted.layoutSubtreeIfNeeded()
            return (window, Surface(container: hosted, editor: editor, scroll: surface.scroll,
                placeCaret: { editor.setCaret($0) }, readState: {
                    let snapshot = editor.document.snapshot()
                    return (snapshot.string(in: 0..<snapshot.length) ?? "", editor.sourceSelection)
                }, selection: { editor.sourceSelection }), editor)
        }
        let (windowA, surfaceA, a) = mountReplica(first), (windowB, surfaceB, b) = mountReplica(second)
        defer { windowA.orderOut(nil); windowB.orderOut(nil) }
        guard a.window === windowA, b.window === windowB, let history = a.undoManager else { throw CaptureError.focus }
        history.groupsByEvent = false
        var updatesA: [Data] = [], updatesB: [Data] = [], mergedB = 0
        a.didProduceUpdate = { updatesA.append($0) }
        b.didProduceUpdate = { updatesB.append($0) }
        b.didApplyRemote = { _, _ in mergedB += 1 }

        let seed = "one 🐝\r\nsecond\r\n"
        a.insertText(seed)
        guard let seedPacket = updatesA.last, b.applyRemote(seedPacket), surfaceB.readState().0 == seed,
              b.sourceSelection.location == 0 else {
            throw CaptureError.editBoundary("replica seed")
        }
        a.setCaret(0)
        b.setCaret(seed.utf16.count - 2)
        let unspecified = NSRange(location: NSNotFound, length: 0)
        a.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
        guard a.isComposingText, updatesA.count == 1, surfaceA.readState().0 == seed, surfaceB.readState().0 == seed else {
            throw CaptureError.editBoundary("private composition on a room replica")
        }
        a.insertText("A", replacementRange: unspecified)
        b.insertText("B")
        guard a.canReplayUndo(redo: false), !history.canUndo else {
            throw CaptureError.editBoundary("local transactions entered the replica history (enabled \(a.usesReplicaUndo), AppKit history \(history.canUndo))")
        }
        guard let updateA = updatesA.last, let updateB = updatesB.last,
              let cursor = second.relativePosition(in: b.document.snapshot(), offset: b.sourceSelection.location, rightAffinity: false),
              first.resolve(cursor) == nil, a.applyRemote(updateB), b.applyRemote(updateA) else {
            throw CaptureError.editBoundary("concurrent updates and relative position")
        }
        guard a.canReplayUndo(redo: false), !history.canUndo else {
            throw CaptureError.editBoundary("peer changes preserved the replica history")
        }
        let expected = "Aone 🐝\r\nsecondB\r\n"
        let expectedCaret = expected.utf16.count - 2
        guard surfaceA.readState().0 == expected, surfaceB.readState().0 == expected,
              b.sourceSelection.location == expectedCaret, first.resolve(cursor) == expectedCaret,
              b.applyRemote(updateA), updatesA.count == 2, updatesB.count == 1, mergedB == 2 else {
            throw CaptureError.editBoundary("converged source, selection and no packet echo")
        }
        func png(_ surface: Surface) throws -> Data {
            guard let data = try render(surface).representation(using: .png, properties: [:]) else { throw CaptureError.bitmap }
            return data
        }
        let withoutCaret = try png(surfaceA)
        a.setPeerCaret(clientID: second.clientID, relativePosition: cursor)
        let withCaret = try png(surfaceA)
        a.setPeerCaret(clientID: second.clientID, relativePosition: nil)
        guard withCaret != withoutCaret, try png(surfaceA) == withoutCaret else {
            throw CaptureError.editBoundary("visible collaborator caret and removal")
        }
        try withCaret.write(to: directory.appendingPathComponent("peer-caret.png"))
        try Data(expected.utf8).write(to: directory.appendingPathComponent("converged-source.txt"))

        windowA.makeKeyAndOrderFront(nil)
        guard windowA.makeFirstResponder(a), windowA.firstResponder === a else { throw CaptureError.focus }
        let undoItem = NSMenuItem(title: "Undo", action: #selector(RustEditorView.undo(_:)), keyEquivalent: "z")
        let redoItem = NSMenuItem(title: "Redo", action: #selector(RustEditorView.redo(_:)), keyEquivalent: "Z")
        a.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
        guard !a.validateUserInterfaceItem(undoItem), !a.replayUndo(redo: false),
              a.isComposingText, updatesA.count == 2 else {
            throw CaptureError.editBoundary("Undo leaves marked text private")
        }
        a.cancelOperation(nil)
        guard a.validateUserInterfaceItem(undoItem), !a.validateUserInterfaceItem(redoItem) else {
            throw CaptureError.editBoundary("native Undo menu validation")
        }
        try sendKey(6, "z", .command, to: windowA, throughApplication: true)
        let undone = "one 🐝\r\nsecondB\r\n"
        guard updatesA.count == 3, let undo = updatesA.last, b.applyRemote(undo),
              surfaceA.readState().0 == undone, surfaceB.readState().0 == undone,
              updatesB.count == 1, a.validateUserInterfaceItem(redoItem) else {
            throw CaptureError.editBoundary("Command-Z reverted only the local edit")
        }
        try sendKey(6, "Z", [.command, .shift], to: windowA, throughApplication: true)
        guard updatesA.count == 4, let redo = updatesA.last, b.applyRemote(redo),
              surfaceA.readState().0 == expected, surfaceB.readState().0 == expected,
              updatesB.count == 1, !a.validateUserInterfaceItem(redoItem) else {
            throw CaptureError.editBoundary("Command-Shift-Z reapplied only the local edit")
        }

        a.setCaret(0)
        a.insertText("!")
        b.setCaret(expectedCaret)
        b.insertText("?")
        let caughtUp = "!Aone 🐝\r\nsecondB?\r\n"
        a.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
        guard a.isComposingText else { throw CaptureError.editBoundary("pending mark before remote change") }
        guard let vectorA = first.stateVector(), let vectorB = second.stateVector(),
              let fromA = first.update(since: vectorB), let fromB = second.update(since: vectorA),
              a.applyRemote(fromB), b.applyRemote(fromA), !a.isComposingText,
              surfaceA.readState().0 == caughtUp, surfaceB.readState().0 == caughtUp else {
            throw CaptureError.editBoundary("state-vector catch-up")
        }

        a.setCaret(a.document.snapshot().length)
        a.insertText(String(repeating: "a source row\r\n", count: 150))
        guard let longUpdate = updatesA.last, b.applyRemote(longUpdate), b.scroll(toLine: 100),
              let firstLine = b.visibleSourceRows().first?.line else { throw CaptureError.editBoundary("viewport setup") }
        a.setCaret(0)
        a.insertText("remote line\r\n")
        guard let lineUpdate = updatesA.last, b.applyRemote(lineUpdate),
              b.visibleSourceRows().first?.line == firstLine + 1 else {
            throw CaptureError.editBoundary("relative viewport anchor")
        }
        print("Two mounted SwiftUI replicas converged, preserved peer edits through native Undo and Redo, and kept the viewport anchored.")
    }
}
#endif
</host:copy>

Capture the scroll view subtree so the desktop and title bar stay out of the
comparison. From a signed-in macOS desktop, build and run both cases.

```sh
mkdir -p target/editor-host
CARGO_TARGET_DIR=target/editor-host cargo rustc --release --locked -p hick-editor --features ffi --lib --crate-type staticlib
swift build --package-path crates/hick-editor --scratch-path target/editor-host/swift -c release -Xlinker -L"$PWD/target/editor-host/release"
target/editor-host/swift/release/compare target/editor-host/native
target/editor-host/swift/release/compare target/editor-host/rust --rust
diff -r target/editor-host/native target/editor-host/rust
target/editor-host/swift/release/compare --verify-edits
target/editor-host/swift/release/compare --verify-pointer-selection target/editor-host/pointer-wrapped wrapped
target/editor-host/swift/release/compare --verify-pointer-selection target/editor-host/pointer-affinity wrapped-affinity
target/editor-host/swift/release/compare --verify-pointer-selection target/editor-host/pointer-shift wrapped-shift
target/editor-host/swift/release/compare --verify-composition-parity target/editor-host/composition-parity
target/editor-host/swift/release/compare --verify-prose-edit
target/editor-host/swift/release/compare --verify-code-context
target/editor-host/swift/release/compare --verify-wrap-reuse
target/editor-host/swift/release/compare --verify-wrap-scroll-reuse
target/editor-host/swift/release/compare --measure examples/projects/blazor-todos/README.md 1
target/editor-host/swift/release/compare --measure examples/projects/blazor-todos/README.md 1 --rust
target/editor-host/swift/release/compare --measure examples/projects/blazor-todos/README.md 128 --rust
target/editor-host/swift/release/compare --measure-wrap examples/projects/blazor-todos/README.md 8
target/editor-host/swift/release/compare --measure-wrap-start
target/editor-host/swift/release/compare --measure-wrap-resize
```

Build the replica-enabled SwiftUI library and mounted collaboration witness
with the matching static archive. The host sends bytes from `didProduceUpdate`
and applies incoming history through `applyRemote` on the UI thread. Use
`setPeerCaret` with the same Yrs relative-position bytes carried by the browser
room. Use `RustEditorRoom` to bind those operations to a native WebSocket. The
host can still apply its own permission checks through `permitsEdit`.

When the host already has readable source, pass it as `savedPreview`. The
view draws this immutable snapshot while the replica receives server history.
Compare the two Rust snapshots before admitting editing. An exact match
keeps the same AppKit view and selection. A mismatch leaves the saved preview
read-only so the host can offer to reopen or refresh the document.

```sh
CARGO_TARGET_DIR=target/editor-native-room cargo rustc --release --locked -p hick-editor --features ffi,collaboration --lib --crate-type staticlib
HICKORY_EDITOR_COLLABORATION=1 swift build --package-path crates/hick-editor --scratch-path target/editor-native-room/swift -c release -Xlinker -L"$PWD/target/editor-native-room/release"
target/editor-native-room/swift/release/compare --verify-collaboration target/editor-native-room/capture
```

The in-process witness supplies its own packet delivery. For a live-room witness,
pass a disposable document's `ws://…/api/ws?doc=doc:…` endpoint to
`compare --verify-room ENDPOINT NEW_OUTPUT_FOLDER`. Seed that document with
`one 😀` and `second line` and use CRLF endings. The witness edits the room,
suspends one replica, resumes it and checks the peer's caret departure.
Pass a proxy endpoint after the output folder to exercise automatic recovery.
Hold its first upgrade open, forward its second connection until the witness
creates `stall-synced`, then discard frames without closing either socket.
Forward later connections once the witness creates `resume-transport`.
The [browser driver](browser-host.md) can instead launch this executable with
`--verify-browser-peer` to exchange edits and inspect carets across the two hosts.

Run `compare --verify-words NEW_OUTPUT_FOLDER` for the word-movement selection replay.
Run `compare --verify-vertical NEW_OUTPUT_FOLDER` for the vertical selection replay.
Run `compare --verify-edit-actions` to replay native deletion and clipboard
actions with an isolated pasteboard.
Run `compare --verify-style-index` to compare background-prepared styles with
synchronous presentation on a large styled document.
Run `compare --verify-long-line NEW_OUTPUT_FOLDER` to compare line-edge
shortcuts and edit the visible end of an oversized row.
Run `compare --verify-horizontal-metrics NEW_OUTPUT_FOLDER` to compare a distant
mixed-width caret with AppKit and check the anchored transition from the estimate.
Run `compare --verify-horizontal-tabs NEW_OUTPUT_FOLDER` to compare a repeating
tab ruler with a configured `NSTextView` and edit an oversized tabbed line.
Run `compare --verify-caret NEW_OUTPUT_FOLDER` to check the native insertion
indicator while the editor has focus.
Run `compare --verify-accessibility` to compare the mounted text-area selectors
with stock AppKit and exercise guarded edits. The replay calls the AppKit
accessibility interface in process. Logical line numbers follow the authored
source even when a line has continuations. Geometry follows the visible rows.

Use fresh output directories for the captures. Exact screenshot comparison
covers the recorded light-appearance keyboard sequence at its backing scale.
The horizontal witness compares source positions in the stock and Rust views.
Full Unicode horizontal geometry, live device input methods and a live
VoiceOver session still need platform acceptance.

<host:copy id="editor-appkit-capture-render">
    @MainActor
    private static func render(_ surface: Surface) throws -> NSBitmapImageRep {
        let scroll = surface.scroll
        scroll.layoutSubtreeIfNeeded()
        guard let bitmap = scroll.bitmapImageRepForCachingDisplay(in: scroll.bounds) else {
            throw CaptureError.bitmap
        }
        scroll.cacheDisplay(in: scroll.bounds, to: bitmap)
        return bitmap
    }

    @MainActor
    private static func record(
        _ action: String, surface: Surface, in folder: URL
    ) throws -> Step {
        let scroll = surface.scroll
        let bitmap = try render(surface)
        guard let png = bitmap.representation(using: .png, properties: [:]) else {
            throw CaptureError.bitmap
        }
        let image = action + ".png"
        try png.write(to: folder.appendingPathComponent(image), options: .atomic)
        let (text, selection) = surface.readState()
        let origin = scroll.contentView.bounds.origin
        return Step(
            action: action,
            text: text,
            selectionUTF16: [selection.location, selection.length],
            scrollOrigin: [origin.x, origin.y],
            image: image
        )
    }
}
</host:copy>

<host:file path="crates/hick-editor/src/ffi.rs"><host:paste select="#editor-c-ownership"/><host:paste select="#editor-c-ranges"/><host:paste select="#editor-c-edit"/><host:paste select="#editor-native-source-pair-policy"/><host:paste select="#editor-native-source-pair-tests"/><host:paste select="#editor-c-ownership-test"/><host:paste select="#editor-browser-wasm-collaboration"/></host:file>
<host:file path="crates/hick-editor/include/hick_editor.h"><host:paste select="#editor-c-header"/></host:file>
<host:file path="crates/hick-editor/Package.swift"><host:paste select="#editor-swift-package"/></host:file>
<host:file path="crates/hick-editor/include/module.modulemap"><host:paste select="#editor-swift-abi-module"/></host:file>
<host:file path="crates/hick-editor/apple/RustEditor.swift"><host:paste select="#editor-swiftui-buffer"/><host:paste select="#editor-swiftui-presentation"/><host:paste select="#editor-swiftui-geometry"/><host:paste select="#editor-swiftui-draw"/><host:paste select="#editor-swiftui-horizontal-metrics"/><host:paste select="#editor-swiftui-insertion-indicator"/><host:paste select="#editor-swiftui-input"/><host:paste select="#editor-swiftui-composition"/><host:paste select="#editor-swiftui-accessibility"/><host:paste select="#editor-swiftui-word-movement"/><host:paste select="#editor-swiftui-vertical-movement"/><host:paste select="#editor-swiftui-edit-actions"/><host:paste select="#editor-swiftui-mutations"/><host:paste select="#editor-swiftui-uikit"/><host:paste select="#editor-swiftui-uikit-scroll"/><host:paste select="#editor-swiftui-uikit-indicator"/><host:paste select="#editor-swiftui-uikit-edits"/><host:paste select="#editor-swiftui-uikit-replicas"/><host:paste select="#editor-swiftui-uikit-presence"/><host:paste select="#editor-swiftui-uikit-responder"/><host:paste select="#editor-swiftui-uikit-indicator-view"/><host:paste select="#editor-swiftui-uikit-peer-overlay"/><host:paste select="#editor-swiftui-room"/></host:file>
<host:file path="crates/hick-editor/examples/ios/Witness.swift"><host:paste select="#editor-swiftui-uikit-witness"/><host:paste select="#editor-swiftui-uikit-replica-witness"/></host:file>
<host:file path="crates/hick-editor/examples/ios/Info.plist"><host:paste select="#editor-swiftui-uikit-witness-app"/></host:file>
<host:file path="crates/hick-editor/examples/macos-reference.swift"><host:paste select="#editor-appkit-surfaces"/><host:paste select="#editor-appkit-capture-types"/><host:paste select="#editor-appkit-capture-replay"/><host:paste select="#editor-appkit-fixture"/><host:paste select="#editor-appkit-word-witness"/><host:paste select="#editor-appkit-workload"/><host:paste select="#editor-appkit-capture-render"/><host:paste select="#editor-appkit-edit-boundary"/><host:paste select="#editor-appkit-edit-actions-witness"/><host:paste select="#editor-appkit-style-index-witness"/><host:paste select="#editor-appkit-long-line-witness"/><host:paste select="#editor-appkit-caret-witness"/><host:paste select="#editor-appkit-composition-reference"/><host:paste select="#editor-appkit-wrapped-composition-witness"/><host:paste select="#editor-appkit-accessibility-witness"/><host:paste select="#editor-appkit-collaboration-witness"/><host:paste select="#editor-appkit-browser-peer"/><host:paste select="#editor-appkit-in-process-peers"/></host:file>
</host:doc>
