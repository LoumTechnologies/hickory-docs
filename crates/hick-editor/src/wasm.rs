#[cfg(feature = "collaboration")]
use crate::collaboration::Collaboration;
use crate::{Buffer, Snapshot, ffi::utf8};
use ropey::RopeBuilder;
use std::{
    alloc::{Layout, alloc_zeroed, dealloc},
    ptr,
};

fn transfer_layout(len: usize) -> Option<Layout> {
    if len == 0 {
        return None;
    }
    Layout::from_size_align(len, align_of::<u64>()).ok()
}

#[unsafe(no_mangle)]
extern "C" fn hick_editor_wasm_alloc(len: usize) -> *mut u8 {
    transfer_layout(len).map_or(ptr::null_mut(), |layout| {
        // SAFETY: the checked layout has nonzero size and supports aligned ABI outputs.
        unsafe { alloc_zeroed(layout) }
    })
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_free(data: *mut u8, len: usize) {
    if let Some(layout) = transfer_layout(len).filter(|_| !data.is_null()) {
        // SAFETY: the host frees this pointer once with its allocation length.
        unsafe { dealloc(data, layout) }
    }
}

#[unsafe(no_mangle)]
extern "C" fn hick_editor_wasm_builder_open() -> *mut RopeBuilder {
    Box::into_raw(Box::new(RopeBuilder::new()))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_builder_append(
    builder: *mut RopeBuilder,
    data: *const u8,
    len: usize,
) -> bool {
    // SAFETY: the caller keeps the builder live and borrows the transfer for this call.
    let (Some(builder), Some(text)) = (unsafe { builder.as_mut() }, unsafe { utf8(data, len) }) else {
        return false;
    };
    builder.append(text);
    true
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_builder_finish(builder: *mut RopeBuilder) -> *mut Buffer {
    if builder.is_null() {
        return ptr::null_mut();
    }
    // SAFETY: finishing consumes the builder exactly once.
    let rope = unsafe { Box::from_raw(builder) }.finish();
    Box::into_raw(Box::new(Buffer::with_rope(rope)))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_builder_close(builder: *mut RopeBuilder) {
    if !builder.is_null() {
        // SAFETY: a cancelled builder has one owner and has not been consumed.
        drop(unsafe { Box::from_raw(builder) });
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_same_text(
    left: *const Snapshot,
    right: *const Snapshot,
) -> bool {
    let (Some(left), Some(right)) = (unsafe { left.as_ref() }, unsafe { right.as_ref() }) else {
        return false;
    };
    left.same_text(right)
}

#[cfg(feature = "collaboration")]
#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_apply_changes(
    replica: *mut Collaboration,
    data: *const u8,
    len: usize,
) -> *mut Vec<u8> {
    let Some(replica) = (unsafe { replica.as_mut() }) else {
        return ptr::null_mut();
    };
    let bytes = if len == 0 {
        &[]
    } else if data.is_null() || len > isize::MAX as usize {
        return ptr::null_mut();
    } else {
        // SAFETY: the caller holds a readable transfer allocation of this length.
        unsafe { std::slice::from_raw_parts(data, len) }
    };
    let mut packet = Vec::new();
    let merged = replica.apply_mapped(bytes, |_, range, text| write_change(&mut packet, range, text));
    merged.map_or(ptr::null_mut(), |_| Box::into_raw(Box::new(packet)))
}

#[cfg(feature = "collaboration")]
fn write_change(packet: &mut Vec<u8>, range: std::ops::Range<usize>, text: &str) {
    packet.extend_from_slice(&(range.start as u32).to_le_bytes());
    packet.extend_from_slice(&(range.end as u32).to_le_bytes());
    packet.extend_from_slice(&(text.len() as u32).to_le_bytes());
    packet.extend_from_slice(text.as_bytes());
}

#[cfg(feature = "collaboration")]
#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_replay_history(replica: *mut Collaboration, backward: bool) -> *mut Vec<u8> {
    let Some(replica) = (unsafe { replica.as_mut() }) else {
        return ptr::null_mut();
    };
    let mut changes = Vec::new();
    let Ok((update, _)) = replica.replay_history_mapped(backward, |_, range, text| {
        write_change(&mut changes, range, text);
    }) else {
        return ptr::null_mut();
    };
    let mut packet = Vec::with_capacity(4 + update.len() + changes.len());
    packet.extend_from_slice(&(update.len() as u32).to_le_bytes());
    packet.extend_from_slice(&update);
    packet.extend_from_slice(&changes);
    Box::into_raw(Box::new(packet))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_replace_many(
    buffer: *mut Buffer,
    base: *const Snapshot,
    input: *const u8,
    len: usize,
    count: usize,
) -> i32 {
    // SAFETY: the browser ABI forwards the existing buffer and input lifetimes.
    unsafe { crate::ffi::hick_editor_replace_utf16_many(buffer, base, input, len, count) }
}
use crate::wrapping::{
    Break, CodeWrapIndex, Options, ProseParagraph, Strategy, code_breaks, measure_and_wrap, measure_prose_and_wrap,
};

const MAX_WRAP_UNITS: usize = 16_384;
const MAX_INDEXED_CODE_UNITS: usize = 262_144;

fn wrap_source(source: &Snapshot, range: &std::ops::Range<usize>) -> Option<(String, usize)> {
    let from = source.utf16_to_byte(range.start)?;
    let to = source.utf16_to_byte(range.end)?;
    let mut authored = String::with_capacity(to.checked_sub(from)?);
    authored.extend(source.chunks(from..to)?);
    Some((authored, from))
}

fn write_code_offsets(
    text: &str,
    points: impl IntoIterator<Item = (Break, u32)>,
    output: &mut [u32],
) -> Option<i32> {
    let mut byte = 0;
    let mut offset = 0;
    let mut count = 0;
    for (point, _) in points {
        for edge in [point.end, point.next] {
            if edge <= byte {
                continue;
            }
            offset += text.get(byte..edge)?.encode_utf16().count();
            *output.get_mut(count)? = offset as u32;
            byte = edge;
            count += 1;
        }
    }
    Some(count as i32)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_index_code_line(
    source: *const Snapshot,
    start: usize,
    end: usize,
) -> *mut CodeWrapIndex {
    let index = (|| {
        if end.checked_sub(start)? > MAX_INDEXED_CODE_UNITS {
            return None;
        }
        CodeWrapIndex::from_snapshot(unsafe { source.as_ref() }?, start..end)
    })();
    index.map_or(ptr::null_mut(), |value| Box::into_raw(Box::new(value)))
}

const HARD_CODE_BREAK: u32 = 1 << 31;

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_export_code_window(
    index: *const CodeWrapIndex,
    start: usize,
    end: usize,
    output: *mut u32,
    capacity: usize,
) -> i32 {
    let result = (|| {
        let units = end.checked_sub(start)?;
        if units > MAX_INDEXED_CODE_UNITS || capacity > 1 + units * 3 || output.is_null() {
            return None;
        }
        let index = unsafe { index.as_ref() }?;
        let (_, points) = index.window(start..end)?;
        // SAFETY: the host owns a writable packet of exactly capacity words.
        let output = unsafe { std::slice::from_raw_parts_mut(output, capacity) };
        *output.first_mut()? = index.continues_at(start)? as u32;
        let mut used = 1;
        for (point, cost) in points {
            let flags = if point.mandatory { HARD_CODE_BREAK } else { 0 };
            output.get_mut(used..used + 3)?.copy_from_slice(&[
                point.end as u32,
                point.next as u32,
                flags | cost,
            ]);
            used += 3;
        }
        Some(used as i32)
    })();
    result.unwrap_or(-1)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_import_code_window(
    source: *const Snapshot,
    start: usize,
    end: usize,
    packet: *const u32,
    words: usize,
) -> *mut CodeWrapIndex {
    let index = (|| {
        let units = end.checked_sub(start)?;
        if units > MAX_INDEXED_CODE_UNITS
            || !(4..=1 + units * 3).contains(&words)
            || packet.is_null()
        {
            return None;
        }
        // SAFETY: the host owns a readable packet of the stated size.
        let packet = unsafe { std::slice::from_raw_parts(packet, words) };
        let (&continuation, entries) = packet.split_first()?;
        if continuation > 1 || entries.len() % 3 != 0 {
            return None;
        }
        let source = unsafe { source.as_ref() }?;
        let (text, _) = wrap_source(source, &(start..end))?;
        let breaks = entries
            .chunks_exact(3)
            .map(|entry| {
                (
                    Break {
                        end: entry[0] as usize,
                        next: entry[1] as usize,
                        mandatory: entry[2] & HARD_CODE_BREAK != 0,
                    },
                    entry[2] & !HARD_CODE_BREAK,
                )
            })
            .collect();
        CodeWrapIndex::from_window(text, breaks, continuation == 1)
    })();
    index.map_or(ptr::null_mut(), |value| Box::into_raw(Box::new(value)))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_indexed_code_offsets(
    index: *const CodeWrapIndex,
    start: usize,
    end: usize,
    output: *mut u32,
) -> i32 {
    let result = (|| {
        let units = end.checked_sub(start)?;
        if units > MAX_WRAP_UNITS || output.is_null() {
            return None;
        }
        let (text, points) = unsafe { index.as_ref() }?.window(start..end)?;
        // SAFETY: the host supplies one output slot for each UTF-16 boundary.
        write_code_offsets(text, points, unsafe {
            std::slice::from_raw_parts_mut(output, units + 1)
        })
    })();
    result.unwrap_or(-1)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_wrap_indexed_code(
    index: *const CodeWrapIndex,
    start: usize,
    end: usize,
    advances: *const u32,
    output: *mut [u32; 4],
    width: u32,
    indent: u32,
) -> i32 {
    let layout = (|| {
        let units = end.checked_sub(start)?;
        if units > MAX_WRAP_UNITS || advances.is_null() || output.is_null() {
            return None;
        }
        let index = unsafe { index.as_ref() }?;
        let (text, _) = index.window(start..end)?;
        // SAFETY: the host supplies a prefix advance array over this UTF-16 window.
        let advances = unsafe { std::slice::from_raw_parts(advances, units + 1) };
        if advances[0] != 0 || advances.windows(2).any(|pair| pair[0] > pair[1]) {
            return None;
        }
        let offsets = wrap_utf16_offsets(text);
        let rows = index.wrap_window(
            start..end,
            Options {
                width,
                continuation_indent: indent,
                strategy: Strategy::Balanced,
            },
            |byte| Some(advances[*offsets.get(byte)?.as_ref()?]),
        )?;
        let count = rows.len();
        // SAFETY: each emitted row consumes source and the host reserved units + 1 rows.
        let output = unsafe { std::slice::from_raw_parts_mut(output, count) };
        for (target, row) in output.iter_mut().zip(rows) {
            let local = |byte: usize| Some(*offsets.get(byte)?.as_ref()? as u32);
            *target = [
                local(row.text.start)?,
                local(row.text.end)?,
                local(row.next)?,
                row.indent,
            ];
        }
        Some(count as i32)
    })();
    layout.unwrap_or(-1)
}

fn wrap_utf16_offsets(text: &str) -> Vec<Option<usize>> {
    let mut utf16 = 0;
    let mut offsets = vec![None; text.len() + 1];
    for (byte, scalar) in text.char_indices() {
        offsets[byte] = Some(utf16);
        utf16 += scalar.len_utf16();
    }
    offsets[text.len()] = Some(utf16);
    offsets
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_code_wrap_offsets(
    source: *const Snapshot,
    start: usize,
    end: usize,
    output: *mut u32,
) -> i32 {
    let result = (|| {
        let units = end.checked_sub(start)?;
        if units > MAX_WRAP_UNITS || output.is_null() {
            return None;
        }
        let source = unsafe { source.as_ref() }?;
        let (text, _) = wrap_source(source, &(start..end))?;
        if text.contains(['\r', '\n']) {
            return None;
        }
        // SAFETY: the host supplies one output slot for each UTF-16 offset.
        let output = unsafe { std::slice::from_raw_parts_mut(output, units + 1) };
        write_code_offsets(&text, code_breaks(&text), output)
    })();
    result.unwrap_or(-1)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_wrap(
    source: *const Snapshot,
    start: usize,
    end: usize,
    advances: *const u32,
    output: *mut [u32; 4],
    width: u32,
    indent: u32,
    code: bool,
) -> i32 {
    unsafe { wrap_rows(source, start..end, advances, output, width, indent, code, &[]) }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_wasm_wrap_paragraph(
    source: *const Snapshot,
    start: usize,
    end: usize,
    advances: *const u32,
    output: *mut [u32; 4],
    width: u32,
    endings: *const u32,
    count: usize,
) -> i32 {
    if endings.is_null() || count == 0 || count > MAX_WRAP_UNITS {
        return -1;
    }
    // SAFETY: the browser holds its array for the duration of this call.
    let endings = unsafe { std::slice::from_raw_parts(endings, count) };
    unsafe { wrap_rows(source, start..end, advances, output, width, 0, false, endings) }
}

unsafe fn wrap_rows(
    source: *const Snapshot,
    range: std::ops::Range<usize>,
    advances: *const u32,
    output: *mut [u32; 4],
    width: u32,
    indent: u32,
    code: bool,
    endings: &[u32],
) -> i32 {
    let layout = (|| {
        let (start, end) = (range.start, range.end);
        let units = end.checked_sub(start)?;
        if units > MAX_WRAP_UNITS || advances.is_null() || output.is_null() {
            return None;
        }
        let source = unsafe { source.as_ref() }?;
        let (authored, from) = wrap_source(source, &range)?;
        if code && authored.contains(['\r', '\n']) {
            return None;
        }
        let paragraph = if endings.is_empty() {
            None
        } else {
            let soft_endings = endings.iter().map(|&offset| {
                let offset = offset as usize;
                if !range.contains(&offset) {
                    return None;
                }
                source.utf16_to_byte(offset)?.checked_sub(from)
            }).collect::<Option<Vec<_>>>()?;
            Some(ProseParagraph::new(&authored, &soft_endings).ok()?)
        };
        let text = paragraph.as_ref().map_or(authored.as_str(), ProseParagraph::text);
        // SAFETY: the host supplies one advance for every projected UTF-16 boundary.
        let advances = unsafe { std::slice::from_raw_parts(advances, text.encode_utf16().count() + 1) };
        if advances[0] != 0 || advances.windows(2).any(|pair| pair[0] > pair[1]) {
            return None;
        }
        let offsets = wrap_utf16_offsets(text);
        let measure = |byte: usize| Some(advances[offsets[byte]?]);
        let options = Options {
            width,
            continuation_indent: if code { indent } else { 0 },
            strategy: Strategy::Balanced,
        };
        let rows = if code {
            measure_and_wrap(text, code_breaks(text), options, measure)?
        } else {
            measure_prose_and_wrap(text, options, measure)?
        };
        let count = rows.len();
        // SAFETY: each row consumes display text except the single empty row.
        let output = unsafe { std::slice::from_raw_parts_mut(output, count) };
        for (target, row) in output.iter_mut().zip(rows) {
            let absolute = |byte: usize| {
                if let Some(projection) = &paragraph {
                    let byte = projection.source_offset(byte)?;
                    Some(source.byte_to_utf16(from + byte)? as u32)
                } else {
                    Some((start + offsets[byte]?) as u32)
                }
            };
            *target = [absolute(row.text.start)?, absolute(row.text.end)?, absolute(row.next)?, row.indent];
        }
        Some(count as i32)
    })();
    layout.unwrap_or(-1)
}
