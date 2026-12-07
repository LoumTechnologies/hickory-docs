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
