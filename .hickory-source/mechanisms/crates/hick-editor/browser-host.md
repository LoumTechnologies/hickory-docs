<webhost:doc xmlns:webhost="http://www.hickorydocs.com/1.0">
# Embed the Rust editor in React

For maintainers mounting a text editor in a browser application. The
Rust buffer owns the document. React mounts a scrolling viewport and a
native textarea that receives only the nearby source window. Within
that window the browser handles input, selection and text rendering.

## Pass source and offsets through the existing ABI

The browser build reuses the native ABI, with additional exports for
short-lived transfers in WebAssembly memory. Those allocations also hold
integer outputs, so allocate with appropriate alignment. The caller frees a
transfer with the same size after the call. Build a large standalone rope
over several browser tasks. Each append validates a bounded UTF-8 chunk, and
only a finished builder becomes an editable buffer. Closing the opening
drops the private builder without exposing a partial document.
When a saved preview and a room live in the same WebAssembly instance, compare
their immutable ropes there. The handoff needs exact text, including line
endings, and can check it without copying source back through JavaScript.
For an established room, an adapter can mirror the committed replacements.
Each record has two UTF-16 offsets in the preceding candidate revision
followed by a byte count and the inserted UTF-8. Return the packet only
when the full room update succeeds.
The browser can use those same replacements to translate local view offsets.
Each endpoint chooses which side of a boundary insertion it follows.
An empty viewport without a source mirror can load the room without
transferring the full seed as a replacement packet.
Peer presence still uses relative positions that survive across revisions.
Reuse resolved peer coordinates across paints until their presence or the
room state changes. Reuse the local anchor while the snapshot and caret match.
Browser rooms use the same actor-only Yrs history as native rooms. A replay
returns one wire update followed by ordered source changes so the workspace
can publish the new draft and the textarea can translate its current
selection. The saved preview waits for admission before exposing history.
When a peer edit shifts a parked tab, carry its scroll inset along with the
translated top row so reattaching keeps the same portion of that row visible.

<webhost:copy id="editor-browser-wasm-allocation">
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
</webhost:copy>

The packed edit entry point uses the same Rust decoder and transaction as the Android bridge.

## Return measured visual rows to a browser host

The browser can shape a single layout unit using its own font metrics. Send
prefix advances for that unit in one call, using fixed-point CSS pixels. The
Rust range is tied to the snapshot that supplied the text. It uses the same
break scoring as the native host and maps its UTF-8 boundaries back to document
UTF-16 offsets. Each result carries the end of visible text and the start of the
next row so a renderer can omit trailing wrap spaces without deleting them.
For a paragraph, send the absolute offsets of the authored endings to fold.
The browser measures the projection and Rust independently builds the same
projection with `ProseParagraph`. Both map across CRLF as one display space.
The size limit bounds each transfer and gives the caller a reason to retain its
ordinary layout for an unusually long unit.

A lexical scan can run in a separate runtime from the shaper. Export only
the selected window's candidate positions, penalties, and hard breaks.
Its leading flag distinguishes an authored line start from a continuation.
Import against the matching snapshot range and validate candidate boundaries
before measuring. The transfer scales with the window being shaped.

<webhost:copy id="editor-browser-wrap-abi">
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
</webhost:copy>

The browser reuses the [native replica ABI](macos-host.md) for collaborative
updates and relative positions.

Create a fresh memory view whenever reading or writing. A Rust allocation can
grow the WebAssembly memory and detach a prior JavaScript view.
The packaged replica loader resolves the room manifest beside its host page.
It admits the same-origin glue and lets that module load the matching library.
Loading a replica starts it empty. The host still chooses the registered
document and opens the room connection explicitly.
The host can supply bytes from a saved read for the same document. The editor
renders that snapshot while the initially empty replica receives the room's
state. A host still holding the saved-source lease may promote the preview
after sync. A byte mismatch keeps the saved preview readable and read-only.

The export type combines the platform export table with the editor ABI.
The wrapping helpers remain optional so the host can detect and fall back
when loading an older module.

<webhost:copy id="editor-browser-wasm-memory">
type EditorExports = WebAssembly.Exports & {
  memory: WebAssembly.Memory;
  hick_editor_wasm_alloc(size: number): number;
  hick_editor_wasm_free(address: number, size: number): void;
  hick_editor_wasm_builder_open?(): number;
  hick_editor_wasm_builder_append?(builder: number, address: number, size: number): boolean;
  hick_editor_wasm_builder_finish?(builder: number): number;
  hick_editor_wasm_builder_close?(builder: number): void;
  hick_editor_wasm_same_text(left: number, right: number): boolean;
  hick_editor_wasm_wrap(snapshot: number, start: number, end: number, advances: number, output: number,
    width: number, indent: number, code: boolean): number;
  hick_editor_wasm_wrap_paragraph(snapshot: number, start: number, end: number, advances: number, output: number,
    width: number, endings: number, count: number): number;
  hick_editor_wasm_code_wrap_offsets?(snapshot: number, start: number, end: number, output: number): number;
  hick_editor_wasm_index_code_line?(snapshot: number, start: number, end: number): number;
  hick_editor_code_wrap_index_open?(data: number, length: number): number;
  hick_editor_wasm_export_code_window?(index: number, start: number, end: number, output: number, capacity: number): number;
  hick_editor_wasm_import_code_window?(snapshot: number, start: number, end: number, packet: number, words: number): number;
  hick_editor_code_wrap_index_close?(index: number): void;
  hick_editor_code_wrap_window_end?(index: number, maximum: number): number;
  hick_editor_wasm_indexed_code_offsets?(index: number, start: number, end: number, output: number): number;
  hick_editor_wasm_wrap_indexed_code?(index: number, start: number, end: number, advances: number, output: number,
    width: number, indent: number): number;
  hick_editor_open(address: number, size: number): number;
  hick_editor_close(buffer: number): void;
  hick_editor_snapshot(buffer: number): number;
  hick_editor_release(snapshot: number): void;
  hick_editor_utf16_length(snapshot: number): number;
  hick_editor_line_count(snapshot: number): number;
  hick_editor_line_at(snapshot: number, offset: number, out: number): number;
  hick_editor_line_utf16(snapshot: number, line: number, out: number): number;
  hick_editor_utf8_range(snapshot: number, start: number, end: number, out: number): number;
  hick_editor_read_utf8(snapshot: number, start: number, end: number, out: number, capacity: number): number;
  hick_editor_replace(buffer: number, snapshot: number, start: number, end: number, input: number, len: number): number;
  hick_editor_wasm_replace_many(buffer: number, snapshot: number, input: number, len: number, count: number): number;
};

type ReplicaExports = EditorExports & {
  hick_editor_replica_open(clientID: number): number;
  hick_editor_replica_open_with_history?(clientID: number): number;
  hick_editor_replica_can_replay_history?(handle: number, backward: boolean): boolean;
  hick_editor_wasm_replay_history?(handle: number, backward: boolean): number;
  hick_editor_replica_close(handle: number): void;
  hick_editor_replica_snapshot(handle: number): number;
  hick_editor_replica_replace(handle: number, snapshot: number, start: number, end: number, data: number, size: number): number;
  hick_editor_replica_replace_joining_history?(handle: number, snapshot: number, start: number, end: number, data: number, size: number): number;
  hick_editor_replica_replace_utf16_many?(handle: number, snapshot: number, data: number, size: number, count: number): number;
  hick_editor_replica_apply(handle: number, data: number, size: number): number;
  hick_editor_wasm_apply_changes(handle: number, data: number, size: number): number;
  hick_editor_replica_vector(handle: number): number;
  hick_editor_replica_diff(handle: number, data: number, size: number): number;
  hick_editor_replica_anchor(handle: number, snapshot: number, offset: number, right: boolean): number;
  hick_editor_replica_resolve(handle: number, data: number, size: number, out: number): number;
  hick_editor_blob_data(blob: number): number;
  hick_editor_blob_len(blob: number): number;
  hick_editor_blob_close(blob: number): void;
};

const encoder = new TextEncoder();
const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true });
export const MAX_WRAP_UNITS = 16_384;
export const MAX_INDEXED_CODE_UNITS = 262_144;

export async function loadEditor(wasm: BufferSource) {
  const { instance, module } = await WebAssembly.instantiate(wasm);
  return bufferOpener(instance.exports as EditorExports, module);
}

function bufferOpener(api: EditorExports, runtime?: CodeWrapRuntime) {
  return Object.assign((source: Uint8Array) => EditorBuffer.open(api, source, runtime), {
    incremental: (source: Uint8Array, cancelled: () => boolean) =>
      EditorBuffer.openIncrementally(api, source, cancelled, runtime),
  });
}

export function openReplica(exports: WebAssembly.Exports, savedPreview?: Uint8Array, bindingsURL?: string): EditorReplica {
  const api = exports as ReplicaExports;
  if (!api.hick_editor_replica_open) throw new Error("Build the editor with the collaboration feature to open a room.");
  if (savedPreview !== undefined && (!api.hick_editor_wasm_same_text || !api.hick_editor_wasm_apply_changes)) {
    throw new Error("Rebuild the Rust room assets to open a saved preview.");
  }
  return new EditorReplica(api, savedPreview, bindingsURL);
}

export async function loadPackagedEditorReplica(base: string | URL, savedPreview?: Uint8Array): Promise<EditorReplica> {
  const runtime = await loadPackagedEditorRoom(base);
  return runtime.openReplica(savedPreview);
}

export async function loadPackagedEditorRoom(base: string | URL) {
  const address = new URL("hick_editor_room.json", base);
  const response = await fetch(address, { cache: "no-cache" });
  if (!response.ok) throw new Error("This browser build does not provide Rust rooms.");
  const manifest: { version?: unknown; module?: unknown } | null = await response.json();
  if (manifest?.version !== 1 || typeof manifest.module !== "string"
    || !/^(?:hick_editor_room|assets\/hick_editor_room-[0-9a-f]{20})\/hick_editor\.js$/.test(manifest.module)) {
    throw new Error("The Rust room asset manifest is incompatible.");
  }
  const bindingsURL = new URL(manifest.module, address).href;
  const module = await import(/* @vite-ignore */ bindingsURL);
  const exports = await module.default() as ReplicaExports;
  return {
    openReplica: (savedPreview?: Uint8Array) => openReplica(exports, savedPreview, bindingsURL),
    openBuffer: bufferOpener(exports, bindingsURL),
  };
}

class Memory {
  constructor(readonly api: EditorExports, readonly codeWrapRuntime?: CodeWrapRuntime) {}

  using<T>(size: number, fn: (pointer: number) => T): T {
    if (size === 0) return fn(0);
    const pointer = this.api.hick_editor_wasm_alloc(size) >>> 0;
    if (pointer === 0) throw new Error("The editor could not allocate a transfer buffer.");
    try {
      return fn(pointer);
    } finally {
      this.api.hick_editor_wasm_free(pointer, size);
    }
  }

  write<T>(bytes: Uint8Array, fn: (pointer: number, size: number) => T): T {
    return this.using(bytes.length, (pointer) => {
      this.bytes(pointer, bytes.length).set(bytes);
      return fn(pointer, bytes.length);
    });
  }

  bytes(pointer: number, size: number): Uint8Array {
    return new Uint8Array(this.api.memory.buffer, pointer, size);
  }

  out<T>(size: number, fill: (pointer: number) => number, read: (view: DataView) => T): T | undefined {
    return this.using(size, (pointer) => {
      if (fill(pointer) !== 0) return undefined;
      return read(new DataView(this.api.memory.buffer, pointer, size));
    });
  }

  range(fill: (pointer: number) => number): Span | undefined {
    return this.out(8, fill, (view) => ({ start: view.getUint32(0, true), end: view.getUint32(4, true) }));
  }
}

</webhost:copy>

Close snapshot and buffer handles explicitly. An editor checks snapshot
ownership before passing its pointer into WebAssembly. Validate the UTF-16
input before encoding so an unpaired surrogate cannot silently alter source.

<webhost:copy id="editor-browser-snapshot">
export interface Span {
  start: number;
  end: number;
}

/** Exact source coordinates and the continuation indent in CSS pixels. */
export interface WrappedRow extends Span { next: number; indent: number }
type CodeWrapRuntime = WebAssembly.Module | string;
export type CodeWrapWorkerRequest =
  | { kind: "open"; runtime: CodeWrapRuntime; byteLength: number }
  | { kind: "append"; bytes: Uint8Array }
  | { kind: "finish" }
  | { kind: "window"; range: Span };
export type CodeWrapWorkerReply =
  | { kind: "ready" }
  | { kind: "error" }
  | { kind: "window"; range: Span; packet?: Uint32Array };
export interface CodeWrapWorker {
  request(range: Span): void;
  close(): void;
}
export interface IndexedCodeLine {
  windowEnd(maximum: number): number | undefined;
  offsets(range: Span): Uint32Array | undefined;
  owns(source: EditorSnapshot): boolean;
  wrap(range: Span, advances: number, output: number, width: number, indent: number): number;
  close(): void;
}

export interface SourceReplacement extends Span { text: string }

function packedReplacements<T>(memory: Memory, edits: readonly SourceReplacement[],
                               apply: (input: number, size: number) => T): T | undefined {
  if (!edits.length) return;
  const texts = new Map<string, { bytes: Uint8Array; offset: number }>();
  let payload = 0;
  for (const edit of edits) {
    if (!validRange(edit) || /[\uD800-\uDFFF]/u.test(edit.text)) return;
    if (!texts.has(edit.text)) {
      const bytes = encoder.encode(edit.text);
      texts.set(edit.text, { bytes, offset: payload });
      payload += bytes.length;
    }
  }
  const table = 16 * edits.length;
  if (table + payload > 0x7fffffff) return;
  return memory.using(table + payload, pointer => {
    const packet = memory.bytes(pointer, table + payload);
    const view = new DataView(packet.buffer, packet.byteOffset, table);
    for (const [index, edit] of edits.entries()) {
      const text = texts.get(edit.text)!;
      const fields = [edit.start, edit.end, text.offset, text.bytes.length];
      for (const [field, value] of fields.entries()) view.setUint32(16 * index + 4 * field, value, true);
    }
    for (const { bytes, offset } of texts.values()) packet.set(bytes, table + offset);
    return apply(pointer, table + payload);
  });
}

export class EditorBuffer {
  private handle: number;
  private readonly memory: Memory;

  private constructor(memory: Memory, handle: number) {
    this.memory = memory;
    this.handle = handle >>> 0;
    if (!this.handle) throw new Error("The editor requires valid UTF-8 source.");
  }

  static open(api: EditorExports, source: Uint8Array, runtime?: CodeWrapRuntime) {
    const memory = new Memory(api, runtime);
    return new EditorBuffer(memory, memory.write(source, (pointer, size) => api.hick_editor_open(pointer, size)));
  }

  static async openIncrementally(api: EditorExports, source: Uint8Array, cancelled: () => boolean,
                                 runtime?: CodeWrapRuntime) {
    const { hick_editor_wasm_builder_open: open, hick_editor_wasm_builder_append: append,
      hick_editor_wasm_builder_finish: finish, hick_editor_wasm_builder_close: close } = api;
    if (cancelled()) return;
    if (!open || !append || !finish || !close) return EditorBuffer.open(api, source, runtime);
    const memory = new Memory(api, runtime);
    const builder = open() >>> 0;
    if (!builder) throw new Error("The editor could not allocate a source builder.");
    const chunkBytes = 128 * 1024;
    let ownsBuilder = true;
    try {
      let deadline = performance.now() + 4;
      for (let start = 0; start < source.length;) {
        let end = Math.min(source.length, start + chunkBytes);
        // Stop before a split scalar. Keep a minimum of one byte so malformed
        // input still reaches Rust's validator.
        while (end > start + 1 && (source[end] & 0xc0) === 0x80) end--;
        if (!memory.write(source.subarray(start, end), (pointer, size) => append(builder, pointer, size))) {
          throw new Error("The editor requires valid UTF-8 source.");
        }
        start = end;
        if (start < source.length && performance.now() >= deadline) {
          await new Promise<void>(resolve => setTimeout(resolve, 0));
          if (cancelled()) return;
          deadline = performance.now() + 4;
        }
      }
      ownsBuilder = false;
      return new EditorBuffer(memory, finish(builder));
    } finally {
      if (ownsBuilder) close(builder);
    }
  }

  snapshot(): EditorSnapshot {
    const handle = this.memory.api.hick_editor_snapshot(this.handle) >>> 0;
    if (!handle) throw new Error("The editor document is closed.");
    return new EditorSnapshot(this.memory, handle);
  }

  replace(snapshot: EditorSnapshot, range: Span, text: string): boolean {
    // TextEncoder substitutes lone surrogates. Refuse that lossy edit.
    if (!snapshot.ownedBy(this.memory) || /[\uD800-\uDFFF]/u.test(text) || !validRange(range)) return false;
    return this.memory.write(encoder.encode(text), (input, size) =>
      this.memory.api.hick_editor_replace(this.handle, snapshot.handle, range.start, range.end, input, size) === 0,
    );
  }

  replaceMany(snapshot: EditorSnapshot, edits: readonly SourceReplacement[]): boolean {
    const send = this.memory.api.hick_editor_wasm_replace_many;
    if (!send || !snapshot.ownedBy(this.memory)) return false;
    return packedReplacements(this.memory, edits,
      (input, size) => send(this.handle, snapshot.handle, input, size, edits.length)) === 0;
  }

  close(): void {
    this.memory.api.hick_editor_close(this.handle);
    this.handle = 0;
  }
}

export class EditorSnapshot {
  constructor(private readonly memory: Memory, private pointer: number) {}

  get handle(): number { return this.pointer; }

  ownedBy(memory: Memory): boolean { return this.memory === memory && this.pointer !== 0; }

  get length(): number { return this.memory.api.hick_editor_utf16_length(this.handle) >>> 0; }
  get lines(): number { return this.memory.api.hick_editor_line_count(this.handle) >>> 0; }

  line(index: number): Span | undefined {
    return this.memory.range((out) => this.memory.api.hick_editor_line_utf16(this.handle, index, out));
  }

  lineAt(offset: number): number | undefined {
    return this.memory.out(4, (out) => this.memory.api.hick_editor_line_at(this.handle, offset, out),
      (view) => view.getUint32(0, true));
  }

  read(range: Span): string | undefined {
    return this.withBytes(range, bytes => decoder.decode(bytes));
  }

  private byteRange(range: Span): Span | undefined {
    if (!validRange(range)) return undefined;
    const api = this.memory.api;
    return this.memory.range((out) => api.hick_editor_utf8_range(this.handle, range.start, range.end, out));
  }

  private withBytes<T>(range: Span, read: (bytes: Uint8Array) => T): T | undefined {
    const bytes = this.byteRange(range);
    if (!bytes) return undefined;
    return this.memory.using(bytes.end - bytes.start, (out) => {
      if (this.memory.api.hick_editor_read_utf8(this.handle, bytes.start, bytes.end, out, bytes.end - bytes.start) !== 0) {
        return undefined;
      }
      return read(this.memory.bytes(out, bytes.end - bytes.start));
    });
  }

  /**
   * Measure one paragraph or code line with cumulative CSS-pixel advances.
   * Supply one advance per UTF-16 boundary plus the initial zero. Inside a
   * surrogate pair, repeat the preceding advance. Widths must be nondecreasing.
   */
  wrap(range: Span, options: { width: number; kind: "prose" | "code"; indent?: number;
    softEndings?: readonly number[]; indexedCode?: IndexedCodeLine },
    measure: (source: string) => ArrayLike<number>): WrappedRow[] | undefined {
    const wrap = this.memory.api.hick_editor_wasm_wrap;
    const { start, end } = range;
    if (!wrap || !this.handle || !validRange({ start, end }) || end - start > MAX_WRAP_UNITS) return undefined;
    const index = options.indexedCode;
    if (index && (options.kind !== "code" || options.softEndings?.length || !index.owns(this))) return undefined;
    const units = (value: number) => Math.round(value * 64);
    const validUnits = (value: number) => Number.isInteger(value) && value >= 0 && value <= 0xffffffff;
    const width = units(options.width);
    const indent = units(options.indent ?? 0);
    if (!validUnits(width) || !width || !validUnits(indent) || indent >= width) return undefined;
    let source = this.read({ start, end });
    if (source === undefined) return undefined;
    const endings = options.softEndings ?? [];
    const wrapParagraph = this.memory.api.hick_editor_wasm_wrap_paragraph;
    const endingPacket = new Uint8Array(endings.length * 4);
    if (endings.length) {
      if (!wrapParagraph || options.kind !== "prose" || endings.length > source.length) return undefined;
      const view = new DataView(endingPacket.buffer);
      let consumed = 0;
      const pieces: string[] = [];
      for (const [index, absolute] of endings.entries()) {
        const offset = absolute - start;
        if (!Number.isInteger(offset) || offset < consumed || offset >= source.length) return undefined;
        const ending = source.startsWith("\r\n", offset) ? 2 : source[offset] === "\n"
          && source[offset - 1] !== "\r" ? 1 : 0;
        if (!ending) return undefined;
        pieces.push(source.slice(consumed, offset), " ");
        consumed = offset + ending;
        view.setUint32(index * 4, absolute, true);
      }
      source = pieces.join("") + source.slice(consumed);
    }
    const advances = measure(source);
    const entries = source.length + 1;
    if (!this.handle || advances.length !== entries || advances[0] !== 0) return undefined;
    const packet = new Uint8Array(entries * 4);
    const prefix = new DataView(packet.buffer);
    let previous = 0;
    for (let index = 0; index < entries; index++) {
      const advance = units(advances[index]);
      if (!validUnits(advance) || advance < previous) return undefined;
      prefix.setUint32(index * 4, advance, true);
      previous = advance;
    }
    if (!this.handle) return undefined;
    return this.memory.write(packet, (input) => this.memory.write(endingPacket, (soft) => {
      return this.memory.using(entries * 16, (output) => {
        const count = index ? index.wrap(range, input, output, width, indent) : soft
          ? wrapParagraph(this.handle, start, end, input, output, width, soft, endings.length)
          : wrap(this.handle, start, end, input, output, width, indent, options.kind === "code");
        if (count < 0 || count > entries) return undefined;
        const rows = new DataView(this.memory.api.memory.buffer, output, count * 16);
        const origin = index ? start : 0;
        return Array.from({ length: count }, (_, index) => {
          const offset = index * 16;
          return { start: origin + rows.getUint32(offset, true), end: origin + rows.getUint32(offset + 4, true),
            next: origin + rows.getUint32(offset + 8, true), indent: rows.getUint32(offset + 12, true) / 64 };
        });
      });
    }));
  }

  codeWrapOffsets(range: Span): Uint32Array | undefined {
    const offsets = this.memory.api.hick_editor_wasm_code_wrap_offsets;
    const { start, end } = range;
    if (!offsets || !this.handle || !validRange(range) || end - start > MAX_WRAP_UNITS) return undefined;
    return readWrapOffsets(this.memory, end - start, output => offsets(this.handle, start, end, output));
  }

  indexCodeLine(range: Span): IndexedCodeLine | undefined {
    const open = this.memory.api.hick_editor_wasm_index_code_line;
    if (!open || !this.memory.api.hick_editor_code_wrap_index_close || !this.handle || !validRange(range)) return;
    return this.ownCodeIndex(range, open(this.handle, range.start, range.end));
  }

  importCodeWindow(range: Span, packet: Uint32Array): IndexedCodeLine | undefined {
    const open = this.memory.api.hick_editor_wasm_import_code_window;
    if (!open || !this.memory.api.hick_editor_code_wrap_index_close || !this.handle || !validRange(range)) return;
    const bytes = new Uint8Array(packet.buffer, packet.byteOffset, packet.byteLength);
    return this.ownCodeIndex(range, this.memory.write(bytes, pointer =>
      open(this.handle, range.start, range.end, pointer, packet.length)));
  }

  private ownCodeIndex({ start, end }: Span, opened: number): IndexedCodeLine | undefined {
    const api = this.memory.api;
    const close = api.hick_editor_code_wrap_index_close;
    const windowEnd = api.hick_editor_code_wrap_window_end, offsets = api.hick_editor_wasm_indexed_code_offsets;
    const wrap = api.hick_editor_wasm_wrap_indexed_code;
    if (!opened || !close) return;
    if (!windowEnd || !offsets || !wrap) { close(opened); return; }
    let handle = opened;
    const ownsWindow = (window: Span) => !!handle && validRange(window) && window.start >= start
      && window.end <= end && window.end - window.start <= MAX_WRAP_UNITS;
    return {
      windowEnd(maximum) {
        if (!handle || !Number.isSafeInteger(maximum) || maximum <= start) return undefined;
        const boundary = windowEnd(handle, Math.min(end, maximum) - start);
        return boundary > 0 ? start + boundary : undefined;
      },
      offsets: window => ownsWindow(window) ? readWrapOffsets(this.memory, window.end - window.start,
        output => offsets(handle, window.start - start, window.end - start, output)) : undefined,
      owns: source => !!handle && source === this,
      wrap: (window, advances, output, width, indent) => ownsWindow(window)
        ? wrap(handle, window.start - start, window.end - start, advances, output, width, indent) : -1,
      close() {
        if (handle) close(handle);
        handle = 0;
      },
    };
  }

  startCodeWrapWorker(reply: (range: Span, packet?: Uint32Array) => void): CodeWrapWorker | undefined {
    const { api, codeWrapRuntime: runtime } = this.memory;
    if (!runtime || !api.hick_editor_code_wrap_index_open || !api.hick_editor_wasm_export_code_window
      || !api.hick_editor_wasm_import_code_window || !api.hick_editor_code_wrap_index_close) return;
    const length = this.length;
    const bytes = this.byteRange({ start: 0, end: length });
    if (!bytes) return;
    let worker: Worker;
    try { worker = new Worker(new URL("./code-wrap-worker.ts", import.meta.url), { type: "module" }); }
    catch { return; }
    let closed = false, ready = false;
    let requested: Span | undefined;
    const close = () => { closed = true; worker.terminate(); };
    const send = (message: CodeWrapWorkerRequest, transfer: Transferable[] = []) => worker.postMessage(message, transfer);
    worker.onerror = event => { event.preventDefault(); close(); };
    worker.onmessage = ({ data }: MessageEvent<CodeWrapWorkerReply>) => {
      if (closed) return;
      if (data.kind === "error") close();
      else if (data.kind === "ready") {
        ready = true;
        if (requested) send({ kind: "window", range: requested });
      } else reply(data.range, data.packet);
    };
    const copySource = async () => {
      send({ kind: "open", runtime, byteLength: bytes.end - bytes.start });
      for (let start = 0; start < length;) {
        // Yield between rope reads. Transfer each chunk instead of cloning a whole document string.
        await new Promise<void>(resolve => setTimeout(resolve, 0));
        if (closed || !this.handle) { close(); return; }
        let end = Math.min(length, start + 65_536);
        if (this.lineAt(end) === undefined) end--;
        const part = this.withBytes({ start, end }, source => source.slice());
        if (!part) { close(); return; }
        send({ kind: "append", bytes: part }, [part.buffer]);
        start = end;
      }
      send({ kind: "finish" });
    };
    void copySource().catch(close);
    return {
      request(range) {
        if (closed) return;
        requested = range;
        if (ready) send({ kind: "window", range });
      },
      close,
    };
  }

  close(): void {
    this.memory.api.hick_editor_release(this.pointer);
    this.pointer = 0;
  }
}

function readWrapOffsets(memory: Memory, units: number, measure: (output: number) => number): Uint32Array | undefined {
  return memory.using((units + 1) * 4, (output) => {
    const count = measure(output);
    if (count < 0 || count > units) return undefined;
    return new Uint32Array(memory.api.memory.buffer, output, count).slice();
  });
}

function validRange(range: Span): boolean {
  return Number.isSafeInteger(range.start) && Number.isSafeInteger(range.end)
    && range.start >= 0 && range.end >= range.start && range.end <= 0xffffffff;
}

type TrackPosition = (offset: number, right?: boolean) => () => number | undefined;

export function offsetAfterEdit(offset: number, { start, end, text }: SourceReplacement, right: boolean): number {
  if (offset < start || offset === start && !right) return offset;
  if (offset >= end) return offset + text.length - (end - start);
  return start + (right ? text.length : 0);
}

export interface EditorDocument {
  snapshot(): EditorSnapshot;
  replace(snapshot: EditorSnapshot, range: Span, text: string): boolean;
  replaceMany?(snapshot: EditorSnapshot, edits: readonly SourceReplacement[]): boolean;
  localHistory?: {
    canReplay(backward: boolean): boolean;
    replay(backward: boolean): readonly SourceReplacement[] | undefined;
    replaceJoining?(snapshot: EditorSnapshot, range: Span, text: string): boolean;
  };
  initialCaret?(): number;
  observeRemote?(listener: (track: TrackPosition) => () => void): () => void;
  deferRemote?(deferred: boolean): void;
  publishCaret?(snapshot: EditorSnapshot, offset: number | undefined): void;
  remoteCarets?(): { client: number; offset: number }[];
  observeCarets?(listener: () => void): () => void;
}

export class EditorReplica implements EditorDocument {
  private handle: number;
  private readonly memory: Memory;
  private preview?: EditorBuffer;
  private readonly remote = new Set<(track: TrackPosition) => () => void>();
  private readonly sourceEdits = new Set<(edits: readonly SourceReplacement[]) => void>();
  private deferred = false;
  private deferredUpdates: Uint8Array[] = [];
  readonly clientID: number;
  readonly localHistory?: EditorDocument["localHistory"];
  private carets = new Map<number, Uint8Array>();
  private resolvedCarets?: { client: number; offset: number }[];
  private localCaret?: { snapshot: EditorSnapshot; offset: number; publish: NonNullable<EditorReplica["onCaret"]> };
  private caretListeners = new Set<() => void>();
  onCaret?: (anchor: Uint8Array | undefined) => void;
  onUpdate?: (update: Uint8Array) => void;
  onInvalidUpdate?: () => void;

  constructor(private readonly api: ReplicaExports, savedPreview?: Uint8Array, bindingsURL?: string) {
    this.memory = new Memory(api, bindingsURL);
    if (savedPreview !== undefined) this.preview = EditorBuffer.open(api, savedPreview, bindingsURL);
    const [clientID] = crypto.getRandomValues(new Uint32Array(1));
    this.clientID = clientID;
    const open = api.hick_editor_replica_open_with_history;
    const canReplay = api.hick_editor_replica_can_replay_history;
    const replay = api.hick_editor_wasm_replay_history;
    if (open && canReplay && replay) {
      this.handle = open(clientID) >>> 0;
      this.localHistory = {
        canReplay: backward => Boolean(this.handle && !this.preview && canReplay(this.handle, backward)),
        replay: backward => {
          if (!this.localHistory?.canReplay(backward) || this.deferred) return;
          const bytes = this.blob(replay(this.handle, backward));
          if (!bytes || bytes.length < 4) { this.onInvalidUpdate?.(); return; }
          const end = 4 + new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint32(0, true);
          const edits = end <= bytes.length ? this.readChanges(bytes.subarray(end)) : undefined;
          if (!edits) { this.onInvalidUpdate?.(); return; }
          this.publishLocalUpdate(bytes.subarray(4, end));
          if (this.carets.size) this.notifyCarets();
          return edits;
        },
      };
      if (api.hick_editor_replica_replace_joining_history) {
        this.localHistory.replaceJoining = (snapshot, range, text) => this.replace(snapshot, range, text, true);
      }
    } else this.handle = api.hick_editor_replica_open(clientID) >>> 0;
  }

  private blob(pointer: number): Uint8Array | undefined {
    if (!pointer) return undefined;
    try {
      return this.memory.bytes(this.api.hick_editor_blob_data(pointer) >>> 0, this.api.hick_editor_blob_len(pointer) >>> 0).slice();
    } finally {
      this.api.hick_editor_blob_close(pointer);
    }
  }

  snapshot(): EditorSnapshot {
    return this.preview?.snapshot() ?? this.roomSnapshot();
  }

  private roomSnapshot(): EditorSnapshot {
    const pointer = this.api.hick_editor_replica_snapshot(this.handle) >>> 0;
    if (!pointer) throw new Error("The collaborative editor is closed.");
    return new EditorSnapshot(this.memory, pointer);
  }

  // Call after the first room sync and while the host's saved-source lease
  // still holds. Keeping the same bytes makes every viewport anchor exact.
  promoteSavedPreview(): boolean {
    const preview = this.preview;
    if (!preview) return this.handle !== 0;
    const saved = preview.snapshot();
    const live = this.roomSnapshot();
    try {
      if (!this.api.hick_editor_wasm_same_text(saved.handle, live.handle)) return false;
      const repaint = Array.from(this.remote, listener => listener(offset => () => offset));
      this.preview = undefined;
      preview.close();
      for (const refresh of repaint) refresh();
      this.notifyCarets();
      return true;
    } finally {
      saved.close();
      live.close();
    }
  }

  replace(snapshot: EditorSnapshot, range: Span, text: string, joining = false): boolean {
    const send = joining ? this.api.hick_editor_replica_replace_joining_history : this.api.hick_editor_replica_replace;
    if (!send || this.preview || !snapshot.ownedBy(this.memory) || /[\uD800-\uDFFF]/u.test(text) || !validRange(range)) return false;
    const update = this.memory.write(encoder.encode(text), (input, size) => this.blob(
      send(this.handle, snapshot.handle, range.start, range.end, input, size),
    ));
    return this.publishLocalUpdate(update);
  }

  replaceMany(snapshot: EditorSnapshot, edits: readonly SourceReplacement[]): boolean {
    const send = this.api.hick_editor_replica_replace_utf16_many;
    if (this.preview || !send || !snapshot.ownedBy(this.memory)) return false;
    const update = packedReplacements(this.memory, edits,
      (input, size) => this.blob(send(this.handle, snapshot.handle, input, size, edits.length)));
    return this.publishLocalUpdate(update);
  }

  private publishLocalUpdate(update: Uint8Array | undefined): boolean {
    if (!update) return false;
    if (update.length) {
      this.resolvedCarets = undefined;
      this.onUpdate?.(update);
    }
    return true;
  }

  vector(): Uint8Array | undefined { return this.blob(this.api.hick_editor_replica_vector(this.handle)); }

  diff(vector: Uint8Array): Uint8Array | undefined {
    return this.memory.write(vector, (input, size) => this.blob(this.api.hick_editor_replica_diff(this.handle, input, size)));
  }

  observeRemote(listener: (track: TrackPosition) => () => void): () => void {
    this.remote.add(listener);
    return () => this.remote.delete(listener);
  }

  observeRemoteEdits(listener: (edits: readonly SourceReplacement[]) => void): () => void {
    if (!this.api.hick_editor_wasm_apply_changes) throw new Error("Rebuild the Rust room assets to observe source edits.");
    this.sourceEdits.add(listener);
    return () => this.sourceEdits.delete(listener);
  }

  private applyAndReadEdits(update: Uint8Array): SourceReplacement[] | undefined {
    const bytes = this.memory.write(update, (input, size) =>
      this.blob(this.api.hick_editor_wasm_apply_changes(this.handle, input, size)));
    return bytes && this.readChanges(bytes);
  }

  private readChanges(bytes: Uint8Array): SourceReplacement[] | undefined {
    const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    const edits: SourceReplacement[] = [];
    for (let offset = 0; offset < bytes.length;) {
      if (bytes.length - offset < 12) return;
      const start = view.getUint32(offset, true);
      const end = view.getUint32(offset + 4, true);
      const size = view.getUint32(offset + 8, true);
      offset += 12;
      if (start > end || size > bytes.length - offset) return;
      edits.push({ start, end, text: decoder.decode(bytes.subarray(offset, offset + size)) });
      offset += size;
    }
    return edits;
  }

  private anchor(snapshot: EditorSnapshot, offset: number, right: boolean): Uint8Array | undefined {
    if (!snapshot.ownedBy(this.memory) || !validRange({ start: offset, end: offset })) return undefined;
    return this.blob(this.api.hick_editor_replica_anchor(this.handle, snapshot.handle, offset, right));
  }

  private resolve(anchor: Uint8Array): number | undefined {
    return this.memory.write(anchor, (input, size) => this.memory.out(4,
      (out) => this.api.hick_editor_replica_resolve(this.handle, input, size, out), (view) => view.getUint32(0, true)));
  }

  publishCaret(snapshot: EditorSnapshot, offset: number | undefined): void {
    const publish = this.onCaret;
    if (this.preview || !publish) return;
    const previous = this.localCaret;
    if (offset !== undefined && previous?.snapshot === snapshot && previous.offset === offset && previous.publish === publish) return;
    const anchor = offset === undefined ? undefined : this.anchor(snapshot, offset, true);
    this.localCaret = anchor && offset !== undefined ? { snapshot, offset, publish } : undefined;
    publish(anchor);
  }

  updateCarets(carets: Map<number, Uint8Array>): void {
    this.carets = carets;
    this.resolvedCarets = undefined;
    this.notifyCarets();
  }

  remoteCarets(): { client: number; offset: number }[] {
    if (this.preview) return [];
    if (this.resolvedCarets) return this.resolvedCarets;
    const visible = [];
    for (const [client, anchor] of this.carets) {
      const offset = this.resolve(anchor);
      if (offset !== undefined) visible.push({ client, offset });
    }
    this.resolvedCarets = visible;
    return visible;
  }

  observeCarets(listener: () => void): () => void {
    this.caretListeners.add(listener);
    return () => this.caretListeners.delete(listener);
  }

  private notifyCarets(): void {
    for (const listener of this.caretListeners) listener();
  }

  deferRemote(deferred: boolean): void {
    if (this.preview) return;
    this.deferred = deferred;
    if (!deferred) {
      for (const update of this.deferredUpdates.splice(0)) if (!this.apply(update)) break;
    }
  }

  apply(update: Uint8Array): boolean {
    if (!this.handle) return false;
    if (this.deferred) {
      this.deferredUpdates.push(update.slice());
      return true;
    }
    const visible = !this.preview;
    const before = visible && this.remote.size && !this.sourceEdits.size ? this.roomSnapshot() : undefined;
    try {
      const readEdits = visible && (this.sourceEdits.size > 0 || (before?.length ?? 0) > 0)
        && Boolean(this.api.hick_editor_wasm_apply_changes);
      let edits: SourceReplacement[] | undefined;
      const track: TrackPosition = readEdits
        ? (offset, right = true) => () => edits?.reduce((at, edit) => offsetAfterEdit(at, edit, right), offset)
        : (offset, right = true) => {
          const anchor = before && this.anchor(before, offset, right);
          return () => anchor && this.resolve(anchor);
        };
      const refresh = visible ? Array.from(this.remote, listener => listener(track)) : [];
      let result: number;
      if (readEdits) {
        edits = this.applyAndReadEdits(update);
        result = edits ? Number(edits.length !== 0) : -1;
      } else {
        result = this.memory.write(update, (input, size) => this.api.hick_editor_replica_apply(this.handle, input, size));
      }
      if (result >= 0) this.resolvedCarets = undefined;
      if (result > 0) {
        if (edits) for (const listener of this.sourceEdits) listener(edits);
        for (const listener of refresh) listener();
      }
      if (result >= 0 && visible && this.carets.size) this.notifyCarets();
      if (result < 0) this.onInvalidUpdate?.();
      return result >= 0;
    } finally {
      before?.close();
    }
  }

  close(): void {
    this.preview?.close();
    this.preview = undefined;
    this.api.hick_editor_replica_close(this.handle);
    this.handle = 0;
    this.deferredUpdates = [];
    this.remote.clear();
    this.sourceEdits.clear();
    this.onUpdate = undefined;
    this.onInvalidUpdate = undefined;
    this.onCaret = undefined;
    this.localCaret = undefined;
    this.resolvedCarets = undefined;
    this.caretListeners.clear();
    this.carets.clear();
  }
}
</webhost:copy>

An existing Hickory room seeds its own source. A new browser replica sends its
state vector and stays read-only until the room answers. On reconnect, reply
with the changes missing from the room's vector. This keeps offline edits in
Yrs and avoids a separate replay queue in the socket.

Give initial sync a deadline so a silent socket cannot keep admission pending.
Once admitted, send a state vector periodically. Its Sync Step 2 reply both
proves the server can still answer and applies any changes missing locally.
Retire only the socket that missed its deadline and keep the replica for retry.

Publish the same source-relative position through both awareness fields.
CodeMirror uses the Yjs cursor object and Rust hosts use the encoded anchor.
For an incoming CodeMirror selection, show its head and let Yrs resolve it
against the current source. Missing history and other shared types never
become raw character offsets in the editor.

Use the room's awareness channel for transient carets. The awareness wrapper
has no source text. Publish only a binary Yrs relative position and resolve it
against the receiving rope, even if the caret arrives ahead of its text edit.
Graceful shutdown removes the local state, and the awareness lease expires if
an abrupt disconnect prevents that message.

<webhost:copy id="editor-browser-room-transport">
import * as encoding from "lib0/encoding";
import * as decoding from "lib0/decoding";
import { messageYjsSyncStep1, messageYjsSyncStep2, messageYjsUpdate } from "y-protocols/sync";
import { Awareness, applyAwarenessUpdate, encodeAwarenessUpdate, removeAwarenessStates } from "y-protocols/awareness";
import { createRelativePositionFromJSON, decodeRelativePosition, Doc, encodeRelativePosition } from "yjs";

function yjsCaret(state: Record<string, unknown>): Uint8Array | undefined {
  const cursor = state.cursor;
  if (!cursor || typeof cursor !== "object" || !("head" in cursor)) return;
  const head = cursor.head;
  if (!head || typeof head !== "object") return;
  const { item, tname, type, assoc } = head as Record<string, unknown>;
  if (type != null || tname != null && tname !== "source") return;
  const affinity = typeof assoc === "number" && assoc < 0 ? -1 : 0;
  if (item == null) {
    if (tname !== "source") return;
    return encodeRelativePosition(createRelativePositionFromJSON({ tname, assoc: affinity }));
  }
  if (typeof item !== "object") return;
  const { client, clock } = item as Record<string, unknown>;
  if (typeof client !== "number" || !Number.isSafeInteger(client) || client < 0
      || typeof clock !== "number" || !Number.isInteger(clock) || clock < 0 || clock > 0xffffffff) return;
  return encodeRelativePosition(createRelativePositionFromJSON({ item: { client, clock }, assoc: affinity }));
}

export function connectEditorRoom(replica: EditorReplica, endpoint: URL,
                                  status: (state: "connecting" | "synced" | "offline" | "error") => void,
                                  current: () => boolean = () => true): () => void {
  let active: WebSocket | undefined;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let probe: ReturnType<typeof setTimeout> | undefined;
  let deadline: ReturnType<typeof setTimeout> | undefined;
  let closed = false;
  let hasLocalEdits = false;
  const presenceDoc = new Doc();
  presenceDoc.clientID = replica.clientID;
  const awareness = new Awareness(presenceDoc);
  let lastCaret = "";
  let admitted = false;
  const field = "hickoryRustCaret";

  function sendAwareness() {
    if (!current() || !admitted || active?.readyState !== WebSocket.OPEN) return;
    const message = encoding.createEncoder();
    encoding.writeUint8(message, 0);
    encoding.writeVarUint(message, 1);
    encoding.writeVarUint8Array(message, encodeAwarenessUpdate(awareness, [replica.clientID]));
    active.send(encoding.toUint8Array(message));
  }
  awareness.on("update", ({ added, updated, removed }: { added: number[]; updated: number[]; removed: number[] }, origin: unknown) => {
    if (origin === "local" && [...added, ...updated, ...removed].includes(replica.clientID)) sendAwareness();
  });
  awareness.on("change", () => {
    const carets = new Map<number, Uint8Array>();
    for (const [client, state] of awareness.getStates()) {
      if (client === replica.clientID) continue;
      const bytes: unknown = state[field];
      const caret = Array.isArray(bytes) && bytes.length > 0 && bytes.length <= 64
        && bytes.every((byte) => Number.isInteger(byte) && byte >= 0 && byte <= 255)
        ? Uint8Array.from(bytes) : yjsCaret(state);
      if (caret) carets.set(client, caret);
    }
    replica.updateCarets(carets);
  });
  replica.onCaret = (anchor) => {
    const value = anchor ? Array.from(anchor) : null;
    const key = JSON.stringify(value);
    if (key === lastCaret) return;
    lastCaret = key;
    const point = anchor ? decodeRelativePosition(anchor) : null;
    awareness.setLocalState({ [field]: value, cursor: point && { anchor: point, head: point } });
  };
  const send = (kind: number, payload: Uint8Array | undefined) => {
    if (!current() || !payload || active?.readyState !== WebSocket.OPEN) return;
    const message = encoding.createEncoder();
    encoding.writeUint8(message, 0); // Hickory's Yjs channel
    encoding.writeVarUint(message, 0); // Yjs sync envelope
    encoding.writeVarUint(message, kind);
    encoding.writeVarUint8Array(message, payload);
    active.send(encoding.toUint8Array(message));
  };
  replica.onUpdate = (update) => {
    hasLocalEdits = true;
    send(messageYjsUpdate, update);
  };
  replica.onInvalidUpdate = fail;

  function expectSync(socket: WebSocket, milliseconds: number) {
    clearTimeout(deadline);
    deadline = setTimeout(() => disconnected(socket), milliseconds);
  }

  function nextProbe(socket: WebSocket) {
    clearTimeout(probe);
    probe = setTimeout(() => {
      if (socket !== active) return;
      if (!current()) { fail(); return; }
      expectSync(socket, 5_000);
      send(messageYjsSyncStep1, replica.vector());
    }, 12_000);
  }

  function disconnected(socket: WebSocket) {
    if (socket !== active) return;
    active = undefined;
    admitted = false;
    clearTimeout(probe);
    clearTimeout(deadline);
    socket.close();
    removeAwarenessStates(awareness, Array.from(awareness.getStates().keys()).filter((client) => client !== replica.clientID), socket);
    status("offline");
    if (!closed) timer = setTimeout(connect, 1_000);
  }

  function connect() {
    if (closed) return;
    if (!current()) { fail(); return; }
    status("connecting");
    if (closed) return;
    const socket = new WebSocket(endpoint);
    active = socket;
    socket.binaryType = "arraybuffer";
    expectSync(socket, 8_000);
    socket.onopen = () => {
      if (socket === active) send(messageYjsSyncStep1, replica.vector());
    };
    socket.onmessage = (event) => {
      if (socket !== active || !(event.data instanceof ArrayBuffer)) return;
      if (!current()) { fail(); return; }
      const frame = new Uint8Array(event.data);
      if (frame[0] !== 0) return;
      try {
        const decoder = decoding.createDecoder(frame.subarray(1));
        while (decoding.hasContent(decoder)) {
          const envelope = decoding.readVarUint(decoder);
          if (envelope === 1) {
            applyAwarenessUpdate(awareness, decoding.readVarUint8Array(decoder), socket);
            continue;
          }
          if (envelope !== 0) return;
          const kind = decoding.readVarUint(decoder);
          const payload = decoding.readVarUint8Array(decoder);
          if (kind === messageYjsSyncStep1) {
            if (hasLocalEdits) send(messageYjsSyncStep2, replica.diff(payload));
          }
          else if (kind === messageYjsSyncStep2 || kind === messageYjsUpdate) {
            if (!replica.apply(payload)) return;
            if (kind === messageYjsSyncStep2) {
              if (socket !== active) return;
              clearTimeout(deadline);
              nextProbe(socket);
              if (!admitted) {
                admitted = true;
                // A fresh clock lets peers redisplay a caret after its lease expired.
                awareness.setLocalState(awareness.getLocalState());
                status("synced");
              }
            }
          } else return;
        }
      } catch {
        fail();
      }
    };
    socket.onclose = () => disconnected(socket);
  }

  function close() {
    if (closed) return;
    closed = true;
    clearTimeout(timer);
    clearTimeout(probe);
    clearTimeout(deadline);
    awareness.setLocalState(null);
    const socket = active;
    active = undefined;
    socket?.close();
    replica.onUpdate = undefined;
    replica.onInvalidUpdate = undefined;
    replica.onCaret = undefined;
    replica.updateCarets(new Map());
    presenceDoc.destroy();
  }
  function fail() {
    close();
    status("error");
  }
  connect();
  return close;
}
</webhost:copy>

## Mount a native input surface over the visible source

The outer viewport represents the height of the document. The browser's own
textarea handles key bindings, selection and composition in the loaded
window. Keep its DOM identity across scrolls so focus can survive a window
change.

<webhost:copy id="editor-browser-mount">
import { useLayoutEffect, useRef } from "react";
import { MAX_INDEXED_CODE_UNITS, MAX_WRAP_UNITS, offsetAfterEdit, type CodeWrapWorker, type EditorDocument,
  type EditorSnapshot, type IndexedCodeLine, type SourceReplacement, type Span, type WrappedRow } from "./buffer";
import "./editor.css";

const ROW_HEIGHT = 18;
const OVERSCAN = 24;
const MAX_WINDOW_UNITS = 32_768;
const IMMEDIATE_WRAP_UNITS = 1024;
const MAX_WINDOWED_LINE_UNITS = 262_144;
const LINE_SHAPE_UNITS = 4096;
const HORIZONTAL_WINDOW_UNITS = 4096;
const MAX_SCROLL_WIDTH = 8_000_000;
const MAX_SCROLL_HEIGHT = 8_000_000;

export type SoftWrap = "prose" | "code";

export function RustEditor({ buffer, readOnly = false, label = "Source editor", softWrap, proseParagraphs }: {
  buffer: EditorDocument; readOnly?: boolean; label?: string; softWrap?: SoftWrap; proseParagraphs?: readonly Span[];
}) {
  const viewport = useRef<HTMLDivElement>(null);
  const spacer = useRef<HTMLDivElement>(null);
  const input = useRef<HTMLTextAreaElement>(null);
  const mounted = useRef<ReturnType<typeof mount>>();
  useLayoutEffect(() => {
    const surface = mount(buffer, viewport.current!, spacer.current!, input.current!);
    mounted.current = surface;
    return () => { mounted.current = undefined; surface.dispose(); };
  }, [buffer]);
  useLayoutEffect(() => { mounted.current?.setSoftWrap(softWrap); }, [buffer, softWrap]);
  useLayoutEffect(() => { mounted.current?.setProseParagraphs(proseParagraphs); }, [buffer, proseParagraphs]);
  return <div className="rust-editor" ref={viewport}>
    <div className="rust-editor-spacer" ref={spacer}>
      <textarea className="rust-editor-field" aria-label={label} wrap="off" spellCheck={false} readOnly={readOnly} ref={input} />
    </div>
  </div>;
}

</webhost:copy>

Read at most 32,768 UTF-16 units. A textarea normalizes CRLF to LF, so keep
the missing CR positions in a compact coordinate map. A lone CR uses the
visible control character so its displayed position stays on the same source
line. Use the native selection to disambiguate edits in repeated text. Fall
back to an observed text difference when the input method changed a wider
range. Never create a replacement boundary inside a surrogate pair.
Use the same bounded source read for vertical windows and windows that start
in the middle of an oversized line. When the viewport moves past a long line,
start at the visible row if overscan would consume the entire text budget.
Count the projected wrap separators and indentation in the textarea budget.
If the projection overflows, map the cut back to a source boundary and
reconstruct the shorter window. A cut through a separator drops the entire
separator, and a cut through a surrogate pair backs up to the whole scalar.
If preceding overscan takes space needed by the viewport, rebuild from the
first visible source row with the same reading anchor.

<webhost:copy id="editor-browser-coordinates">
// Workspace tabs detach these nodes temporarily without releasing their
// bounded native input window or source-relative undo transactions.
export function createRustEditorSurface(parent: HTMLElement, buffer: EditorDocument, label: string, readOnly: boolean,
                                        session?: SourceSession, onHistoryChange?: () => void) {
  const owner = parent.ownerDocument;
  const element = owner.createElement("div");
  element.className = "rust-editor";
  const spacer = owner.createElement("div");
  spacer.className = "rust-editor-spacer";
  const input = owner.createElement("textarea");
  input.className = "rust-editor-field";
  input.setAttribute("aria-label", label);
  input.wrap = "off";
  input.spellcheck = false;
  input.readOnly = readOnly;
  element.append(spacer);
  spacer.append(input);
  parent.append(element);
  let surface;
  try {
    surface = mount(buffer, element, spacer, input, session, onHistoryChange);
  } catch (error) {
    element.remove();
    throw error;
  }
  return {
    input,
    viewport: element,
    visibleRows: surface.visibleRows,
    visiblePreviewOffsets: surface.visiblePreviewOffsets,
    sourceY: surface.sourceY,
    inlineRect: surface.inlineRect,
    occurrenceRect: surface.occurrenceRect,
    caretRect: surface.caretRect,
    lineCount: surface.lineCount,
    lineLength: surface.lineLength,
    scrollToLine: surface.scrollToLine,
    blockRect: surface.blockRect,
    observePresence: (listener: () => void) => buffer.observeCarets?.(listener),
    update(name: string, readonly: boolean) {
      input.setAttribute("aria-label", name);
      input.readOnly = readonly;
      if (readonly) surface.clearSelectionGroup();
      surface.publishHistory();
    },
    history: surface.history,
    replay: surface.replayCommand,
    position: surface.position,
    positionAt: surface.positionAt,
    sourceOffsetAtPoint: surface.sourceOffsetAtPoint,
    offsetAt: surface.offsetAt,
    isComposing: surface.isComposing,
    reveal: surface.revealLocation,
    captureNavigationViewport: surface.captureNavigationViewport,
    restoreNavigationViewport: surface.restoreNavigationViewport,
    selection: surface.selection,
    setSoftWrap: surface.setSoftWrap,
    setProseParagraphs: surface.setProseParagraphs,
    get softWrap() { return surface.softWrap; },
    selectRange: surface.selectRange,
    selectMatches: surface.selectMatches,
    selectRectangle: surface.selectRectangle,
    addCursor: surface.addCursor,
    groupActive: surface.groupActive,
    replaceMatch: surface.replaceMatch,
    replaceMatches: surface.replaceMatches,
    setSourceInput: surface.setSourceInput,
    setInputPlanner: surface.setInputPlanner,
    get interaction() { return surface.interaction; },
    detach() {
      if (!surface.suspend()) return false;
      element.remove();
      return true;
    },
    attach(next: HTMLElement) {
      next.append(element);
      surface.resume();
    },
    session: surface.session,
    dispose() { surface.dispose(); element.remove(); },
  };
}

interface Selection extends Span {
  direction: "forward" | "backward" | "none";
  upstream?: true;
}

type SelectionTarget = Span & Partial<Pick<Selection, "direction" | "upstream">>;
interface SelectionGroup {
  ranges: readonly Selection[];
  primary: number;
  goalColumn?: number;
}
const SOURCE_SELECTION_LIMIT = 256;

interface SourceChange { at: number; removed: string; inserted: string }

interface SourceEdit {
  changes: readonly SourceChange[];
  before: Selection;
  after: Selection;
  onReplay?: (backward: boolean) => void;
  groupBefore?: SelectionGroup;
  groupAfter?: SelectionGroup;
}

type InputPlan = {
  change: SourceChange | null;
  selection: Selection;
  isolate?: boolean;
  applied?: (committed: readonly SourceChange[]) => void;
};
type InputPlanner = (change: SourceChange, before: Selection, after: Selection, kind?: string) => InputPlan | undefined;

type SourceInput = (change: SourceChange, after: Span) => {
  changes: readonly SourceChange[];
  selection: Span;
  onReplay?: SourceEdit["onReplay"];
  applied: () => void;
} | false | undefined;

interface SoftBreak { at: number; indent: number }

class TextWindow {
  readonly text: string;
  readonly crlf: number[] = [];
  private readonly rawText: string;
  private readonly seams: { offset: number; start: number; end: number }[] = [];

  constructor(readonly first: number, readonly last: number, readonly start: number, private readonly raw: string,
    private readonly clippedCRLF: boolean, breaks: SoftBreak[] = [], folds: number[] = [], leadingIndent = 0) {
    this.rawText = raw.replace(/\r\n|\r/g, (ending, offset: number) => {
      if (ending === "\r") return "\u240d";
      this.crlf.push(offset - this.crlf.length);
      return "\n";
    });
    // CRLF is already one display unit. Replace that one unit with a space;
    // either side still maps to the original two-unit authored ending.
    let display = this.rawText;
    if (folds.length) {
      const chars = display.split("");
      for (const at of folds) {
        const local = this.rawLocal(at);
        if (local !== undefined && chars[local] === "\n") chars[local] = " ";
      }
      display = chars.join("");
    }
    const pieces: string[] = [];
    let prior = 0;
    let added = leadingIndent;
    if (leadingIndent) {
      pieces.push(" ".repeat(leadingIndent));
      this.seams.push({ offset: 0, start: 0, end: leadingIndent });
    }
    for (const { at, indent } of breaks) {
      const offset = this.rawLocal(at);
      if (offset === undefined || offset <= prior || offset >= this.rawText.length) continue;
      const marker = "\n" + " ".repeat(indent);
      const start = offset + added;
      this.seams.push({ offset, start, end: start + marker.length });
      pieces.push(display.slice(prior, offset), marker);
      prior = offset;
      added += marker.length;
    }
    this.text = this.seams.length ? pieces.join("") + display.slice(prior) : display;
  }

  projected(snapshot: EditorSnapshot, breaks: SoftBreak[], folds: number[], leadingIndent = 0): TextWindow {
    if (!breaks.length && !folds.length && !leadingIndent) return this;
    const projected = new TextWindow(this.first, this.last, this.start, this.raw, this.clippedCRLF, breaks, folds, leadingIndent);
    if (projected.text.length <= MAX_WINDOW_UNITS) return projected;
    const cut = MAX_WINDOW_UNITS - Number(isInsidePair(projected.text, MAX_WINDOW_UNITS));
    return readWindow(snapshot, this.first, this.start, projected.source(cut))
      .projected(snapshot, breaks, folds, leadingIndent);
  }

  seam(offset: number) {
    const seam = this.lastSeam(offset, "start");
    return seam && offset <= seam.end ? seam : undefined;
  }

  source(offset: number): number {
    const seam = this.lastSeam(offset, "start");
    return this.rawSource(seam ? seam.offset + Math.max(0, offset - seam.end) : offset);
  }

  private rawSource(offset: number): number {
    let low = 0;
    let high = this.crlf.length;
    while (low < high) {
      const middle = (low + high) >>> 1;
      if (this.crlf[middle] < offset) low = middle + 1;
      else high = middle;
    }
    return this.start + offset + low;
  }

  private rawLocal(offset: number): number | undefined {
    let low = 0;
    let high = this.rawText.length;
    while (low < high) {
      const middle = (low + high) >>> 1;
      if (this.rawSource(middle) < offset) low = middle + 1;
      else high = middle;
    }
    return this.rawSource(low) === offset ? low : undefined;
  }

  local(offset: number, beforeSeam = false): number | undefined {
    const raw = this.rawLocal(offset);
    if (raw === undefined) return;
    const seam = this.lastSeam(raw - Number(beforeSeam), "offset");
    return seam ? seam.end + raw - seam.offset : raw;
  }

  private lastSeam(value: number, key: "start" | "offset") {
    let low = 0, high = this.seams.length;
    while (low < high) {
      const mid = (low + high) >>> 1;
      if (this.seams[mid][key] <= value) low = mid + 1;
      else high = mid;
    }
    return this.seams[low - 1];
  }

  replacement(text: string): string {
    return this.crlf.length || this.clippedCRLF ? text.replace(/\n/g, "\r\n") : text;
  }
}

function windowAt(snapshot: EditorSnapshot, first: number, count: number, top = first,
  focus?: { row: number; offset: number }, keepVisibleLine = false): TextWindow {
  const last = Math.min(snapshot.lines - 1, first + count - 1);
  let start = snapshot.line(first)?.start ?? 0;
  const visible = snapshot.line(top);
  if (visible && (visible.start - start >= MAX_WINDOW_UNITS - 2
    || keepVisibleLine && visible.end - start > MAX_WINDOW_UNITS && visible.end - visible.start <= MAX_WRAP_UNITS + 2)) {
    first = top;
    start = visible.start;
  }
  if (focus) {
    const line = snapshot.line(focus.row);
    if (line && focus.offset - start >= MAX_WINDOW_UNITS - 2) {
      first = focus.row;
      start = Math.max(line.start, focus.offset - (MAX_WINDOW_UNITS >>> 1));
      // Place a synthetic start on a Unicode scalar boundary.
      if (snapshot.lineAt(start) === undefined) start++;
    }
  }
  return readWindow(snapshot, first, start, Math.min(snapshot.line(last)?.end ?? snapshot.length, start + MAX_WINDOW_UNITS));
}

function readWindow(snapshot: EditorSnapshot, first: number, start: number, end: number): TextWindow {
  let raw = snapshot.read({ start, end }) ?? snapshot.read({ start, end: end - 1 }) ?? "";
  if (raw.startsWith("\n") && start > 0 && snapshot.read({ start: start - 1, end: start }) === "\r") {
    start++;
    raw = raw.slice(1);
  }
  if (raw.endsWith("\r") && snapshot.read({ start: start + raw.length, end: start + raw.length + 1 }) === "\n") {
    raw = raw.slice(0, -1);
  }
  const firstEnd = snapshot.line(first)?.end ?? 0;
  const clippedCRLF = start + raw.length < firstEnd
    && snapshot.read({ start: firstEnd - 2, end: firstEnd }) === "\r\n";
  return new TextWindow(first, snapshot.lineAt(start + raw.length) ?? first, start, raw, clippedCRLF);
}

function isInsidePair(text: string, offset: number): boolean {
  const before = text.charCodeAt(offset - 1);
  const after = text.charCodeAt(offset);
  return before >= 0xd800 && before <= 0xdbff && after >= 0xdc00 && after <= 0xdfff;
}

export function changedSpan(before: string, after: string, targeted?: Span): { old: Span; text: string } {
  if (targeted && targeted.start >= 0 && targeted.start <= targeted.end && targeted.end <= before.length) {
    const end = after.length - (before.length - targeted.end);
    if (end >= targeted.start && end <= after.length
      && before.slice(0, targeted.start) === after.slice(0, targeted.start)
      && before.slice(targeted.end) === after.slice(end)
      && !isInsidePair(before, targeted.start) && !isInsidePair(before, targeted.end)
      && !isInsidePair(after, targeted.start) && !isInsidePair(after, end)) {
      return { old: targeted, text: after.slice(targeted.start, end) };
    }
  }
  let start = 0;
  const common = Math.min(before.length, after.length);
  while (start < common && before[start] === after[start]) start++;
  if (isInsidePair(before, start) || isInsidePair(after, start)) start--;

  let suffix = 0;
  while (suffix < common - start && before[before.length - suffix - 1] === after[after.length - suffix - 1]) {
    suffix++;
  }
  if (isInsidePair(before, before.length - suffix) || isInsidePair(after, after.length - suffix)) suffix--;
  return {
    old: { start, end: before.length - suffix },
    text: after.slice(start, after.length - suffix),
  };
}

</webhost:copy>

One range stays in the native textarea. Paint secondary ranges in the
existing overlay using the same source windows as the native selection.
A pointer or native selection change retires the group. While a group is
active, intercept insertion and deletion before the textarea mutates.
Plan every replacement against the current snapshot and keep the before
and after groups with one history entry. Composition retires the group
and resumes ordinary native input at the primary range.

Near a window edge, rebase the textarea from the rope while retaining a
valid selection. If the selection lies outside the new window, keep its
source position until the reader clicks somewhere else or resumes editing.
During composition, keep the current window until the browser commits its
value. Delegate every final edit to the snapshot that the native control
displayed. An empty composition result cancels the draft. Some native engines
remove the provisional selection even on cancellation, so reinstall the retained
source selection instead of diffing that deletion into the rope. Canceling must
not add history or discard a prior redo branch; a nonempty committed result still
uses the original composition range and normal guarded source transaction.
A composing `beforeinput` may arrive before `compositionstart`; retain that
original range immediately and keep the subsequent start event idempotent.
Neither the early `deleteByComposition` nor later preedit updates may publish
source or rebase the composing window.

On the next animation frame, resolve the remote anchors and draw only the
carets inside the current viewport. Measure their horizontal position using
the same text and font as the textarea. The overlay stays out of input hit
testing and the plain editor does not create it.

Keep undo and redo in source coordinates because swapping the textarea's value
can discard its native history. Record one entry per input transaction and
check the exact affected text before replay. A remote source change retires
the history because the old absolute offsets no longer describe the shared
document. Select All retains the full source range and highlights its intersection
with the current textarea. Clipboard commands and direct replacements operate on
that source range even if only a fraction is currently in the native control.
Leave Shift-Up and Shift-Down to the textarea while the movement fits on screen.
At the viewport edge, keep the original source anchor and the measured caret
column as the active edge advances into another window. Measure only the rows
involved in the movement. Retain a source column for lines too wide to measure
as a single row. Reversing direction can carry the active edge past the anchor.
Mouse selection stays native inside the text field. When a primary drag crosses a
vertical viewport edge, keep the native anchor as a source offset and scroll by
animation frame. Hit-test the visible row with the browser's text metrics and
paint only the part of the selection that fits in the current textarea.

A room can deliver source changes while its textarea is detached. Resolve the
selection and top-row anchors against the new revision and update the retained
view state. Restore the mapped coordinates when the native node reattaches,
when the browser can measure it again.

An oversized visible line uses a native scrollbar on the outer viewport. Its
physical width is bounded, and the scrollbar maps to the line's estimated
logical width. Keep the textarea aligned with the viewport and scroll its
content within one small slice. A horizontal pan can expose a different slice
without changing the Rust selection or publishing an edit. The inner textarea
still supplies glyph positioning and handles pointer and keyboard input.

When balanced wrapping is enabled, install soft breaks only in the native
textarea's bounded window. Two caret positions around a break can describe
the same source offset. Retain the upstream side of a collapsed selection
when a refresh or Undo reconstructs an existing break. If a break moves, the
selection still keeps its source offset. The mapping keeps authored spaces
and CRLF addressable and never copies an inserted wrap newline or indentation
to source. Rows away
from the viewport start with their ordinary height. Store only discovered
extra heights in a sparse prefix index, then keep the logical scroll anchor
stable when a nearby row first gets measured.

Measure short lines during viewport installation. For a longer visible line,
keep its literal source in the textarea and gather native DOM advances across
animation frames. Use a separate hidden range so pointer and caret geometry
can be queried while wrapping is pending. An edit retires measurements for
the old snapshot, and a resize retires rows measured at the old width. Pause
attachment during composition so the textarea keeps its marked input.
Measure only the byte-mapped positions the Rust code solver can use. Where
space boundaries isolate simple monospace code, cache the browser's advances
at measured offsets in identical slices. Bound the cache and clear it when
the font probe changes. Keep a single native range for tabs and text
whose shaping can depend on context across those boundaries. When
width or font metrics change, capture the authored offset of the top visual
row before replacing the index. Use the new row containing that offset and
preserve the pixel inset within it. Set the scroll position once the native
textarea has its projected text and geometry. A long line restores that
anchor when its deferred measurements arrive, keeping the caret visible if
it was visible before the change.

For an oversized line, use overlapping 4,096-unit shaping windows.
Keep only breaks from complete visual rows, then resume at the next authored
offset. Once the row index is ready, mount the visible rows and nearby rows
in the same textarea. Place that slice at its vertical position and map
selection, edits and clipboard operations through its authored offsets.
At the boundary between oversized lines, measure the next visible line even
while the preceding line is still mounted. Project the installed breaks for
each line in the shared slice so the textarea and scroll index agree.
The horizontal window stays available while measurements are pending.
If the reader scrolls below a line before its breaks arrive, measure the
current top source row's position before adding those breaks. Shift the
scroll offset by the added height before installing the new native window.
If another long line becomes visible, stop measurements for a line that
has left the viewport and start the visible one. The canceled line can be
measured again when the reader returns, using any matching glyph advances
still in the slice cache.
For code, ask Rust for one break index over the current document revision.
This lets the first visible row inherit an open comment or string from an
earlier row. Cache measured breaks by authored row, since two rows with the
same text can have different legal breaks. Measure at the index's boundaries
and give the authored line ending zero display width. An edit retires the
index and its row cache. A change of wrap width retires the row cache.

When the document exceeds the Wasm indexing limit, use isolated rows and
retain one completed oversized-row layout. Identical isolated rows can reuse
those breaks after an edit, even if the row moved. Context-dependent rows
can still reuse measured glyph advances when their spelling is unchanged.
If the textarea starts at a continuation, map its leading indentation to
the same source offset so copying that slice preserves the original bytes.

When a host supplies paragraph ranges for the current snapshot, shape one
bounded paragraph at a time. Group members share the measured visual rows,
while gutters and source lookups continue to resolve individual authored
lines. A source transaction retires those ranges until the host supplies
its analysis of the new snapshot. During a local edit within an authored
line, carry forward the visible paragraph ranges that still map to the new
source. This keeps authored soft line endings folded while analysis catches
up. The host's new paragraph ranges replace this provisional layout.
Before the browser applies an oversized committed insertion, use its live
selection to identify the Rust range. Apply the same newline conversion as
the textarea and mount the bounded result around the new caret. Native
composition continues to own its provisional text.

For a move inside one textarea, the browser determines the drop point and
reports deletion and insertion separately. Hold its first change in the
textarea until the second identifies the destination. Translate the drop
point through the original window, then apply both replacements in one Rust
transaction. The original source provides the moved text, including any line
endings or spaces the native window projected. A stale snapshot or incomplete
sequence restores the display from the source.

### Keep large vertical source coordinates out of CSS geometry

A million CRLF rows exceed Gecko's accepted element height at the default font.
The source tail could be installed while its enormous spacer collapsed, allowing
a later scroll event to retire the intended input window. Source guards refused
the edit, but typing at EOF did not work. Cap the physical spacer at eight million
pixels and keep source layout, selection, wrapping and reading anchors in logical
pixels through `verticalViewport.top`.

Map scrollbar positions proportionally over the complete source range. Rebase
only the mounted textarea and peer markers into physical coordinates; their
native glyphs and line height stay unchanged. Retain an exact requested logical
position across browser scroll quantization. A wheel delta still advances native
logical pixels (or native line/page units), while dragging the scrollbar covers
the full source. Clip overscan at the physical spacer boundary so a child cannot
silently enlarge that range. Small sources keep scale one and their existing
geometry. Release the wheel listener with the rest of the mounted surface.

<webhost:copy id="editor-browser-input">
interface SourceViewport { selection: Selection; top: number; left: number; inputLeft: number; logicalTop?: number }
interface SourceSession { viewport: SourceViewport; undo: SourceEdit[]; redo: SourceEdit[] }

interface WrappedParagraph extends Span {
  first: number;
  last: number;
  starts: number[];
  breaks: SoftBreak[];
}

function wrappedPart(breaks: readonly SoftBreak[], offset: number) {
  let low = 0, high = breaks.length;
  while (low < high) {
    const middle = (low + high) >>> 1;
    if (breaks[middle].at <= offset) low = middle + 1;
    else high = middle;
  }
  return low;
}

class SoftRowIndex {
  readonly breaks = new Map<number, SoftBreak[]>();
  readonly paragraphs = new Map<number, WrappedParagraph>();
  private readonly prefix = new Map<number, number>();

  constructor(readonly lines: number) {}

  add(line: number, breaks: SoftBreak[]) {
    if (!breaks.length || this.breaks.has(line)) return;
    this.breaks.set(line, breaks);
    this.adjust(line, breaks.length);
  }

  remove(line: number) {
    const breaks = this.breaks.get(line);
    if (!breaks) return;
    this.breaks.delete(line);
    this.adjust(line, -breaks.length);
  }

  addParagraph(paragraph: WrappedParagraph) {
    if (this.paragraphs.has(paragraph.first)) return;
    const { first, last, breaks } = paragraph;
    this.adjust(first, breaks.length);
    for (let line = first; line <= last; line++) {
      this.paragraphs.set(line, paragraph);
      if (line !== first) this.adjust(line, -1);
    }
  }

  private adjust(line: number, difference: number) {
    if (!difference) return;
    for (let index = line + 1; index <= this.lines; index += (index & -index) >>> 0) {
      this.prefix.set(index, (this.prefix.get(index) ?? 0) + difference);
    }
  }

  top(line: number): number {
    let rows = line;
    for (let index = line; index > 0; index -= (index & -index) >>> 0) {
      rows += this.prefix.get(index) ?? 0;
    }
    return rows * ROW_HEIGHT;
  }

  lineAt(y: number): number {
    let low = 0, high = this.lines;
    while (low + 1 < high) {
      const mid = low + Math.floor((high - low) / 2);
      if (this.top(mid) <= y) low = mid;
      else high = mid;
    }
    return low;
  }
}

function mount(buffer: EditorDocument, viewport: HTMLDivElement, spacer: HTMLDivElement, input: HTMLTextAreaElement,
               initially?: SourceSession, onHistoryChange?: () => void) {
  let snapshot = buffer.snapshot();
  let window = windowAt(snapshot, 0, 1);
  let parked: Selection | undefined;
  let selectionGroup: SelectionGroup | undefined;
  let composing = false;
  let compositionSelection: { source: Selection; local?: Span } | undefined;
  let verticalGoal: { column: number; x?: number; inSource: boolean } | undefined;
  let pending: (Selection & { kind: string }) | undefined;
  let detached = initially?.viewport;
  const undo = initially?.undo ?? [];
  const redo = initially?.redo ?? [];
  let historyRun: { edit: SourceEdit; kind: string } | undefined;
  let interaction = 0;
  let publishedHistory = 0;

  function history() {
    const enabled = !detached && !composing && !input.readOnly;
    return {
      sourceUndo: enabled && (buffer.localHistory?.canReplay(true) ?? undo.length > 0),
      sourceRedo: enabled && (buffer.localHistory?.canReplay(false) ?? redo.length > 0),
    };
  }
  function publishHistory() {
    if (!onHistoryChange) return;
    const { sourceUndo, sourceRedo } = history();
    const next = Number(sourceUndo) + 2 * Number(sourceRedo);
    if (next === publishedHistory) return;
    publishedHistory = next;
    onHistoryChange();
  }
  const overlay = document.createElement("div");
  overlay.className = "rust-editor-presence";
  overlay.setAttribute("aria-hidden", "true");
  const measure = document.createElement("span");
  measure.className = "rust-editor-caret-measure";
  const wrapMeasure = measure.cloneNode() as HTMLSpanElement;
  Object.assign(wrapMeasure.style, { position: "fixed", left: "0", top: "0" });
  const fontProbe = measure.cloneNode() as HTMLSpanElement;
  fontProbe.style.width = "max-content";
  fontProbe.textContent = "0".repeat(32);
  let inlineMeasure: HTMLSpanElement | undefined;
  let measuredInline: { window: TextWindow; row: number; node: Text } | undefined;
  const graphemes = typeof Intl.Segmenter === "function" ? new Intl.Segmenter(undefined, { granularity: "grapheme" }) : undefined;
  const groupMarks = document.createElement("div");
  overlay.append(measure, wrapMeasure, fontProbe, groupMarks);
  spacer.append(overlay);
  let fontProbeWidth = fontProbe.getBoundingClientRect().width;
  const presence = buffer.remoteCarets ? overlay : undefined;
  const markers = new Map<number, HTMLElement>();
  let caretFrame: number | undefined;
  let hasCaret = false;
  const view = input.ownerDocument.defaultView!;
  const geckoHistory = view.navigator.userAgent.includes("Firefox/");
  const webkitHistory = view.navigator.userAgent.includes("AppleWebKit/")
    && !/(Chrome|Chromium|Edg|OPR)\//.test(view.navigator.userAgent);
  let horizontal: { row: number; scale: number; startX: number; position: number; nativeLeft: number } | undefined;
  let verticalSlice: { row: number; firstPart: number; lastPart: number; y: number } | undefined;
  let columnWidth: number | undefined;
  let drag: { id: number; x: number; y: number; anchor?: number } | undefined;
  let dragFrame: number | undefined;
  let nativeMove: { base: EditorSnapshot; before: Selection; text: string; landed: boolean;
    refused?: boolean; deletion?: { window: TextWindow; range: Span; value: string }; insertion?: number } | undefined;
  let softWrap: SoftWrap | undefined;
  let requestedSoftWrap: SoftWrap | undefined;
  let wrapRows: SoftRowIndex | undefined;
  let wrapAnchor: { row: number; inset: number; source?: number } | undefined;
  let wrapWidth = 0;
  const wrapCache = new Map<string, SoftBreak[]>();
  const longWrapCache = new Map<string, SoftBreak[]>();
  const sliceAdvances = new Map<string, Float64Array>();
  let windowedWrapCache: { raw: string; relative: SoftBreak[] } | undefined;
  const attemptedWindowedLines = new Set<number>();
  let longWrapFrame: number | undefined;
  let measuringLongWrapRow: number | undefined;
  let windowedCode: IndexedCodeLine | undefined;
  let codeContext: IndexedCodeLine | null | undefined;
  let codeWorker: CodeWrapWorker | null | undefined;
  let codeWorkerTimer: number | undefined;
  let requestedCodeWindow: Span | undefined;
  let largeCodeWindow: { range: Span; index: IndexedCodeLine } | undefined;
  let pendingCodeWindow: { range: Span; packet: Uint32Array } | undefined;
  const contextualWrapCache = new Map<number, SoftBreak[]>();
  let longWrapAnchor: { row: number; offset: number; inset: number; caret?: number; fallbackTop?: number } | undefined;
  let paragraphs: readonly Span[] | undefined;
  let requestedParagraphs: readonly Span[] | undefined;

  const layoutTop = (line: number) => wrapRows?.top(line) ?? line * ROW_HEIGHT;
  const lineTop = (line: number) => {
    const group = wrapRows?.paragraphs.get(line);
    return group ? paragraphSlice(group, group.starts[line - group.first]).y : layoutTop(line);
  };
  const logicalAt = (y: number) => wrapRows?.lineAt(y) ?? Math.max(0, Math.floor(y / ROW_HEIGHT));
  const displayHeight = () => Math.max(viewport.clientHeight, lineTop(snapshot.lines));
  let verticalScale = 1;
  let physicalTop = 0;
  let retainedTop = 0;
  let nativeInputTop = 0;
  const verticalViewport = {
    get top() {
      return viewport.scrollTop === physicalTop ? retainedTop : viewport.scrollTop * verticalScale;
    },
    set top(value: number) {
      const target = Math.max(0, Math.min(displayHeight() - viewport.clientHeight, value));
      const physical = target / verticalScale;
      viewport.scrollTop = physical;
      physicalTop = viewport.scrollTop;
      retainedTop = Math.abs(physicalTop - physical) <= 1 ? target : physicalTop * verticalScale;
      rebaseNativeTop();
    },
  };
  const nativeY = (y: number) => y - verticalViewport.top + viewport.scrollTop;
  function rebaseNativeTop() { input.style.top = `${nativeY(nativeInputTop)}px`; }
  function setNativeTop(y: number) { nativeInputTop = y; rebaseNativeTop(); }
  function updateScrollHeight() {
    const top = verticalViewport.top;
    const logicalHeight = displayHeight();
    const physicalHeight = Math.min(MAX_SCROLL_HEIGHT, logicalHeight);
    verticalScale = Math.max(1, (logicalHeight - viewport.clientHeight) / Math.max(1, physicalHeight - viewport.clientHeight));
    spacer.style.height = `${physicalHeight}px`;
    // An overscanned native window must not extend the physical scroll range.
    spacer.style.overflow = verticalScale > 1 ? "clip" : "";
    verticalViewport.top = top;
  }
  function wheel(event: WheelEvent) {
    if (verticalScale <= 1 || composing || event.ctrlKey || !event.deltaY) return;
    const unit = event.deltaMode === 1 ? ROW_HEIGHT : event.deltaMode === 2 ? viewport.clientHeight : 1;
    const before = verticalViewport.top;
    verticalViewport.top += event.deltaY * unit;
    if (verticalViewport.top !== before) {
      // Preventing the vertical default also suppresses a diagonal wheel's X.
      if (event.deltaX) (horizontal ? viewport : input).scrollLeft += event.deltaX * unit;
      event.preventDefault();
    }
  }


  function paragraphSlice(group: WrappedParagraph, offset: number) {
    const part = wrappedPart(group.breaks, offset);
    return { start: group.breaks[part - 1]?.at ?? group.start, end: group.breaks[part]?.at ?? group.end,
      y: layoutTop(group.first) + part * ROW_HEIGHT, continuation: part > 0 };
  }

  function visualSlice(row: number, offset: number, upstream = false) {
    const search = offset - Number(upstream);
    const group = wrapRows?.paragraphs.get(row);
    if (group) return paragraphSlice(group, search);
    const span = snapshot.line(row);
    if (!span) return undefined;
    const breaks = wrapRows?.breaks.get(row) ?? [];
    const part = wrappedPart(breaks, search);
    return { start: breaks[part - 1]?.at ?? span.start, end: breaks[part]?.at ?? contentEnd(span),
      y: layoutTop(row) + part * ROW_HEIGHT, continuation: part > 0 };
  }

  function visualSliceAtY(row: number, y: number) {
    const line = snapshot.line(row);
    if (!line) return undefined;
    const group = wrapRows?.paragraphs.get(row);
    const breaks = group?.breaks ?? wrapRows?.breaks.get(row) ?? [];
    const part = Math.max(0, Math.min(breaks.length, Math.floor((y - layoutTop(group?.first ?? row)) / ROW_HEIGHT)));
    return { start: breaks[part - 1]?.at ?? group?.start ?? line.start,
      end: breaks[part]?.at ?? group?.end ?? contentEnd(line),
      y: layoutTop(group?.first ?? row) + part * ROW_HEIGHT, continuation: part > 0 };
  }

  function paragraphAt(line: number) {
    if (softWrap !== "prose" || !paragraphs?.length) return undefined;
    const at = snapshot.line(line)?.start;
    if (at === undefined) return undefined;
    let low = 0, high = paragraphs.length;
    while (low < high) {
      const mid = (low + high) >>> 1;
      if (paragraphs[mid].start <= at) low = mid + 1;
      else high = mid;
    }
    const span = paragraphs[low - 1];
    if (!span || at >= span.end || span.end - span.start > 2048) return undefined;
    const first = snapshot.lineAt(span.start), last = snapshot.lineAt(span.end);
    if (first === undefined || last === undefined || last <= first || last - first >= 16
      || snapshot.line(first)?.start !== span.start) return undefined;
    const tail = snapshot.line(last);
    return tail && contentEnd(tail) === span.end ? { ...span, first, last } : undefined;
  }

  function nativePartStart(offset: number, continuation: boolean) {
    const local = window.local(offset);
    if (!continuation || local === undefined) return local;
    const seam = window.seam(local);
    return seam ? seam.start + Number(seam.offset !== 0) : local;
  }

  // A source edit is not a reason to discard the paragraph layout. Map
  // unaffected paragraphs immediately; only reclassify the edited paragraph
  // locally while its authoritative Markdown parse runs in the worker.
  function visibleParagraphsAfterEdit(edits: readonly (SourceReplacement & { expected: string })[]) {
    if (softWrap !== "prose" || !paragraphs?.length || edits.length !== 1) return undefined;
    const edit = edits[0];
    const delta = edit.text.length - (edit.end - edit.start);
    const carried: Span[] = [];
    for (const group of paragraphs) {
      if (group.end < edit.start) carried.push(group);
      else if (edit.end < group.start) carried.push({ start: group.start + delta, end: group.end + delta });
      else if (group.start <= edit.start && edit.end <= group.end) {
        const old = snapshot.read(group);
        if (old === undefined || group.end + delta - group.start > 2048) continue;
        const fresh = old.slice(0, edit.start - group.start) + edit.text + old.slice(edit.end - group.start);
        let start = 0, at = 0, count = 0, last = 0;
        const flush = () => {
          if (count > 1) carried.push({ start: group.start + start, end: group.start + last });
          count = 0;
        };
        for (const raw of fresh.split("\n")) {
          const row = raw.replace(/\r$/, "");
          // Structural and explicit breaks are never provisionally joined.
          if (!row.trim() || /^\s*(?:#|>|[+*-]\s|\d+[.)]\s|[`~]{3}|<|[-=_*]{3})/.test(row) ||
              /[|<]/.test(row) || (/[\r\n]/.test(edit.text + edit.expected) && /(?: {2}|\\)$/.test(row))) flush();
          else {
            if (!count) start = at;
            count++;
            last = at + row.length;
            if (count === 16) flush();
          }
          at += raw.length + 1;
        }
        flush();
      }
    }
    return carried.length ? carried : undefined;
  }

  // The index owns one exact revision. A row's spelling cannot tell us
  // whether a preceding line opened a block comment or a raw string.
  function currentCodeContext(span: Span): IndexedCodeLine | undefined {
    if (softWrap !== "code" || snapshot.lines <= 1) return;
    if (snapshot.length > MAX_INDEXED_CODE_UNITS) {
      return codeWindowCovers(largeCodeWindow?.range, span) ? largeCodeWindow?.index : undefined;
    }
    if (codeContext === undefined) {
      codeContext = snapshot.indexCodeLine({ start: 0, end: snapshot.length }) ?? null;
    }
    return codeContext ?? undefined;
  }

  function codeWindowCovers(outer: Span | undefined, inner: Span) {
    return outer && inner.start >= outer.start && inner.end <= outer.end;
  }

  function requestCodeWindow(top: number, visible: number) {
    if (softWrap !== "code" || detached || snapshot.length <= MAX_INDEXED_CODE_UNITS
      || snapshot.lines <= 1 || input.clientWidth <= 28 || codeWorker === null) return;
    let range: Span | undefined;
    for (let line = top; line < Math.min(snapshot.lines, top + visible + OVERSCAN); line++) {
      const span = snapshot.line(line);
      if (!span || span.end - span.start > MAX_INDEXED_CODE_UNITS) {
        if (range) break;
        continue;
      }
      if (range && span.end - range.start > MAX_INDEXED_CODE_UNITS) break;
      range = { start: range?.start ?? span.start, end: span.end };
      if (line >= top + visible - 1 && codeWindowCovers(largeCodeWindow?.range, range)) return;
    }
    if (!range || range.start === range.end || codeWindowCovers(largeCodeWindow?.range, range)
      || codeWindowCovers(requestedCodeWindow, range)) return;
    requestedCodeWindow = range;
    if (codeWorker) { codeWorker.request(range); return; }
    if (codeWorkerTimer !== undefined) return;
    const source = snapshot;
    codeWorkerTimer = view.setTimeout(() => {
      codeWorkerTimer = undefined;
      const worker = source.startCodeWrapWorker((range, packet) => {
        if (source !== snapshot || !packet || requestedCodeWindow?.start !== range.start
          || requestedCodeWindow.end !== range.end) return;
        pendingCodeWindow = { range, packet };
        applyCodeWindow();
      });
      codeWorker = worker ?? null;
      if (requestedCodeWindow) worker?.request(requestedCodeWindow);
    }, 80);
  }

  function applyCodeWindow() {
    if (composing || detached || !pendingCodeWindow || !wrapRows) return;
    const { range, packet } = pendingCodeWindow;
    pendingCodeWindow = undefined;
    if (requestedCodeWindow?.start !== range.start || requestedCodeWindow.end !== range.end) return;
    const index = snapshot.importCodeWindow(range, packet);
    if (!index) return;
    const old = largeCodeWindow;
    const top = logicalAt(verticalViewport.top);
    const inset = verticalViewport.top - lineTop(top);
    const selection = selected();
    const fragment = visualSliceAtY(top, verticalViewport.top);
    retainLongWrapAnchor(top, inset);
    cancelLongWrap();
    for (let line = snapshot.lineAt(range.start) ?? 0; line < snapshot.lines; line++) {
      const span = snapshot.line(line);
      if (!span || span.start >= range.end) break;
      if (codeWindowCovers(old?.range, span)) continue;
      wrapRows.remove(line);
      attemptedWindowedLines.delete(line);
    }
    largeCodeWindow = { range, index };
    old?.index.close();
    wrapAnchor = { row: top, inset, source: fragment?.start };
    install(selection, true);
  }

  function cacheContextualWrap(line: number, breaks: SoftBreak[]) {
    if (contextualWrapCache.size >= 512) contextualWrapCache.delete(contextualWrapCache.keys().next().value!);
    contextualWrapCache.set(line, breaks);
  }

  function releaseCodeContext() {
    codeContext?.close();
    codeContext = undefined;
    codeWorker?.close();
    codeWorker = undefined;
    if (codeWorkerTimer !== undefined) view.clearTimeout(codeWorkerTimer);
    codeWorkerTimer = undefined;
    requestedCodeWindow = pendingCodeWindow = undefined;
    largeCodeWindow?.index.close();
    largeCodeWindow = undefined;
    contextualWrapCache.clear();
  }

  function renewWrapIndex(provisional?: readonly Span[]) {
    paragraphs = requestedParagraphs = provisional;
    longWrapAnchor = undefined;
    attemptedWindowedLines.clear();
    cancelLongWrap();
    releaseCodeContext();
    if (!wrapRows) return;
    const row = Math.min(snapshot.lines - 1, logicalAt(verticalViewport.top));
    const inset = Math.max(0, verticalViewport.top - lineTop(row));
    wrapRows = new SoftRowIndex(snapshot.lines);
    if (detached) return;
    wrapAnchor = { row, inset };
    updateScrollHeight();
    verticalViewport.top = lineTop(row);
  }

  function setProseParagraphs(next?: readonly Span[]) {
    requestedParagraphs = next;
    if (composing || paragraphs === next) return;
    const row = logicalAt(verticalViewport.top);
    const inset = verticalViewport.top - layoutTop(row);
    paragraphs = next;
    if (softWrap !== "prose" || detached) return;
    retainLongWrapAnchor(row, inset);
    attemptedWindowedLines.clear();
    cancelLongWrap();
    wrapRows = new SoftRowIndex(snapshot.lines);
    wrapAnchor = { row, inset };
    install(selected(), true);
  }

  function releaseWrapMeasurement() {
    if (longWrapFrame !== undefined) view.cancelAnimationFrame(longWrapFrame);
    longWrapFrame = undefined;
    wrapMeasure.replaceChildren();
  }

  function cancelLongWrap() {
    releaseWrapMeasurement();
    windowedCode?.close();
    windowedCode = undefined;
    measuringLongWrapRow = undefined;
  }

  function longWrapRowIsVisible(row: number) {
    const y = lineTop(row);
    return y + ROW_HEIGHT > verticalViewport.top && y < verticalViewport.top + viewport.clientHeight;
  }

  function beginLongWrap(row: number) {
    const pending = measuringLongWrapRow;
    if (pending !== undefined) {
      if (pending === row || longWrapRowIsVisible(pending) || !longWrapRowIsVisible(row)) return false;
      if (longWrapAnchor?.row === pending) longWrapAnchor = undefined;
      cancelLongWrap();
    }
    measuringLongWrapRow = row;
    return true;
  }

  function slicedAdvance(raw: string) {
    // In the fixed-width editor font, ASCII spaces separate these glyph
    // runs even when a quoted string contains emoji from a fallback font.
    if (!/^[\x20-\x7e\u{1f300}-\u{1faff}\ufe0f\u200d]+$/u.test(raw)) return measureRow(raw, wrapMeasure);
    let start = 0, end = 0, prefix = 0;
    let slice = "";
    let cached: Float64Array | undefined;
    let measure: ((offset: number) => number) | undefined;
    function localAdvance(offset: number) {
      if (offset === 0) return 0;
      const known = cached?.[offset];
      if (known !== undefined && !Number.isNaN(known)) return known;
      const width = (measure ??= measureRow(slice, wrapMeasure))(offset);
      if (cached) cached[offset] = width;
      return width;
    }
    return (offset: number) => {
      while (offset > end) {
        prefix += localAdvance(end - start);
        start = end;
        const maximum = start + 1023;
        const space = raw.lastIndexOf(" ", maximum);
        if (maximum >= raw.length) end = raw.length;
        else if (space >= start + 512) end = space + 1;
        else {
          const next = raw.indexOf(" ", maximum);
          end = next < 0 ? raw.length : next + 1;
        }
        slice = raw.slice(start, end);
        measure = undefined;
        cached = sliceAdvances.get(slice);
        if (!cached && slice.length <= 1024) {
          if (sliceAdvances.size >= 64) sliceAdvances.delete(sliceAdvances.keys().next().value!);
          cached = new Float64Array(slice.length + 1).fill(NaN);
          sliceAdvances.set(slice, cached);
        }
      }
      return prefix + localAdvance(offset - start);
    };
  }

  // Measure the same DOM ranges as the short-line path. Give each frame a
  // small budget and keep the measuring node independent of hit testing.
  function measureDeferredWrap(raw: string, range: Span, width: number, kind: SoftWrap,
    completed: (rows: WrappedRow[] | undefined, indent: number) => void, codeIndex?: IndexedCodeLine) {
    if (longWrapFrame !== undefined) return;
    const source = snapshot;
    const advance = slicedAdvance(raw);
    const advances = new Float64Array(range.end - range.start + 1);
    const indent = kind === "code" ? 2 : 0;
    const indentWidth = indent ? measureRow(" ".repeat(indent))(indent) : 0;
    const edges = codeIndex ? codeIndex.offsets(range) : kind === "code" ? source.codeWrapOffsets(range) : undefined;
    if (codeIndex && !edges?.length) { completed(undefined, indent); return; }
    let index = 0;
    let previous = 0;
    const count = edges?.length ?? raw.length;
    const frame = () => {
      longWrapFrame = undefined;
      if (detached || source !== snapshot || softWrap !== kind || width !== input.clientWidth - 4) {
        cancelLongWrap();
        return;
      }
      if (composing) { longWrapFrame = view.requestAnimationFrame(frame); return; }
      const deadline = view.performance.now() + 3;
      const limit = Math.min(count, index + 512);
      do {
        const offset = edges?.[index] ?? index + 1;
        advances.fill(advances[previous], previous + 1, offset);
        const displayedOffset = Math.min(offset, raw.length);
        advances[offset] = isInsidePair(raw, displayedOffset) ? advances[previous] : advance(displayedOffset);
        previous = offset;
        index++;
      } while (index < limit && view.performance.now() < deadline);
      if (index < count) { longWrapFrame = view.requestAnimationFrame(frame); return; }

      releaseWrapMeasurement();
      const rows = source.wrap(range, { width, kind, indent: indentWidth, indexedCode: codeIndex }, () => advances);
      completed(rows, indent);
    };
    longWrapFrame = view.requestAnimationFrame(frame);
  }

  function prepareLongWrap(raw: string, line: number, range: Span, width: number, kind: SoftWrap,
    context?: IndexedCodeLine) {
    measureDeferredWrap(raw, range, width, kind, (rows, indent) => {
      const relative = rows?.slice(0, -1).map(row => ({ at: row.next - range.start, indent })) ?? [];
      if (context) cacheContextualWrap(line, relative);
      else {
        if (longWrapCache.size >= 16) longWrapCache.delete(longWrapCache.keys().next().value!);
        longWrapCache.set(raw, relative);
      }
      measuringLongWrapRow = undefined;
      publishLongWrap(line, { start: range.start, end: range.start + raw.length }, relative.length > 0);
    }, context);
  }

  function publishLongWrap(line: number, range: Span, wrapped: boolean, windowed?: SoftBreak[]) {
    const selection = selected();
    const caret = selection.direction === "backward" ? selection.start : selection.end;
    const top = lineTop(line);
    const anchor = longWrapAnchor?.row === line && longWrapAnchor.fallbackTop !== undefined
      && Math.abs(verticalViewport.top - longWrapAnchor.fallbackTop) < 1
      ? longWrapAnchor : undefined;
    if (longWrapAnchor?.row === line) longWrapAnchor = undefined;
    const wasVisible = anchor ? anchor.caret === caret : caret >= range.start && caret <= range.end && top + ROW_HEIGHT > verticalViewport.top
      && top < verticalViewport.top + viewport.clientHeight;
    if (windowed?.length && wrapRows) {
      const scrollY = verticalViewport.top;
      const readingRow = logicalAt(scrollY);
      const oldTop = lineTop(readingRow);
      wrapRows.add(line, windowed);
      const shift = lineTop(readingRow) - oldTop;
      if (shift) {
        updateScrollHeight();
        verticalViewport.top = scrollY + shift;
      }
    }
    install(selection, true, wasVisible);
    if (wrapped && (anchor || wasVisible)) input.scrollLeft = 0;
    if (anchor) {
      const y = visualSlice(line, anchor.offset)?.y;
      const caretY = wasVisible ? visualSlice(line, caret, selection.upstream)?.y : undefined;
      if (y !== undefined) {
        verticalViewport.top = caretY === undefined ? y + anchor.inset
          : Math.min(caretY, Math.max(y + anchor.inset, caretY + ROW_HEIGHT - viewport.clientHeight));
        if (verticalSlice) install(selection);
      }
    }
    scheduleCarets();
  }

  function prepareWindowedLine(line: number, span: Span) {
    const width = input.clientWidth - 4;
    const kind = softWrap;
    if (!kind || detached || width <= 24 || attemptedWindowedLines.has(line)
      || span.end - span.start > MAX_WINDOWED_LINE_UNITS || !beginLongWrap(line)) return false;
    const content = contentEnd(span);
    const source = snapshot;
    const begin = () => {
      longWrapFrame = undefined;
      if (detached || source !== snapshot || softWrap !== kind || width !== input.clientWidth - 4) {
        cancelLongWrap();
        return;
      }
      if (composing) { longWrapFrame = view.requestAnimationFrame(begin); return; }
      const context = currentCodeContext(span);
      layoutWindowedLine(line, span.start, context ? span.end : content, content, source, kind, width, context);
    };
    longWrapFrame = view.requestAnimationFrame(begin);
    return true;
  }

  function layoutWindowedLine(line: number, first: number, end: number, content: number, source: EditorSnapshot,
    kind: SoftWrap, width: number, context?: IndexedCodeLine) {
    const range = { start: first, end };
    const cached = context ? undefined : windowedWrapCache;
    const raw = cached?.raw.length === end - first ? source.read(range) : undefined;
    if (raw !== undefined && cached?.raw === raw) {
      attemptedWindowedLines.add(line);
      const rows = cached.relative.map(point => ({ at: first + point.at, indent: point.indent }));
      measuringLongWrapRow = undefined;
      publishLongWrap(line, range, rows.length > 0, rows);
      return;
    }
    windowedCode = kind === "code" && !context ? source.indexCodeLine(range) : undefined;
    const index = context ?? windowedCode;
    const finish = (rows?: SoftBreak[]) => {
      attemptedWindowedLines.add(line);
      cancelLongWrap();
      if (!rows) return;
      const text = context ? undefined : raw ?? source.read(range);
      if (text !== undefined) {
        windowedWrapCache = { raw: text, relative: rows.map(point => ({ at: point.at - first, indent: point.indent })) };
      }
      publishLongWrap(line, { start: first, end: content }, rows.length > 0, rows);
    };
    if (kind === "code" && !index) { finish(); return; }
    const breaks: SoftBreak[] = [];
    const next = (start: number) => {
      // Include the authored line ending in the final window, even when
      // it falls just beyond the display text's measurement budget.
      let limit = start + LINE_SHAPE_UNITS >= content ? end : start + LINE_SHAPE_UNITS;
      if (index) limit = index.windowEnd(limit) ?? start;
      else if (source.lineAt(limit) === undefined) limit--;
      if (limit <= start) { finish(); return; }
      let raw = source.read({ start, end: Math.min(limit, content) });
      if (!index && raw && limit < end && graphemes) {
        const cluster = graphemes.segment(raw).containing(raw.length - 1);
        if (cluster) {
          raw = raw.slice(0, cluster.index);
          limit = start + raw.length;
        }
      }
      if (!raw) { finish(); return; }
      measureDeferredWrap(raw, { start, end: limit }, width, kind, (rows, indent) => {
        const final = limit === end;
        const commit = final ? (rows?.length ?? 0) - 1 : Math.max(1, (rows?.length ?? 0) - 8);
        if (!rows || commit < 0 || commit >= rows.length || breaks.length + commit > 16_384) {
          finish();
          return;
        }
        for (let row = 0; row < commit; row++) breaks.push({ at: rows[row].next, indent });
        if (!final) {
          const resumed = rows[commit - 1].next;
          if (resumed > start) next(resumed);
          else finish();
          return;
        }
        finish(breaks);
      }, index);
    };
    next(first);
  }

  function prepareVisibleLongWrap(text: TextWindow, top: number) {
    const width = input.clientWidth - 4;
    if (!softWrap || detached || width <= 24
      || measuringLongWrapRow !== undefined && longWrapRowIsVisible(measuringLongWrapRow)) return;
    const stop = text.source(text.text.length);
    for (let line = top; line <= text.last && lineTop(line) < verticalViewport.top + viewport.clientHeight; line++) {
      const span = snapshot.line(line);
      if (!span || paragraphAt(line) || wrapRows?.breaks.has(line)) continue;
      if (span.end - span.start <= IMMEDIATE_WRAP_UNITS) continue;
      const context = currentCodeContext(span);
      const content = contentEnd(span);
      const end = context ? span.end : content;
      if (end - span.start > MAX_WRAP_UNITS) {
        if (prepareWindowedLine(line, span)) return;
        continue;
      }
      if (span.start < text.start || span.end > stop) continue;
      if (content - span.start <= IMMEDIATE_WRAP_UNITS) continue;
      const raw = snapshot.read({ start: span.start, end: content });
      if (!raw || (context ? contextualWrapCache.has(line) : longWrapCache.has(raw))) continue;
      if (beginLongWrap(line)) {
        prepareLongWrap(raw, line, { start: span.start, end }, width, softWrap, context);
        return;
      }
    }
  }

  function retainLongWrapAnchor(top: number, inset: number) {
    const previous = wrapRows?.breaks.get(top);
    const span = previous && snapshot.line(top);
    if (previous && span && span.end - span.start > IMMEDIATE_WRAP_UNITS) {
      const part = Math.min(previous.length, Math.floor(Math.max(0, inset) / ROW_HEIGHT));
      const selection = selected();
      const caret = selection.direction === "backward" ? selection.start : selection.end;
      const caretY = snapshot.lineAt(caret) === top ? visualSlice(top, caret, selection.upstream)?.y : undefined;
      const visible = caretY !== undefined && caretY + ROW_HEIGHT > verticalViewport.top
        && caretY < verticalViewport.top + viewport.clientHeight;
      longWrapAnchor = { row: top, offset: previous[part - 1]?.at ?? span.start,
        inset: Math.max(0, inset) % ROW_HEIGHT, caret: visible ? caret : undefined };
    } else if (longWrapAnchor?.row !== top) longWrapAnchor = undefined;
  }

  function resetWrapMetrics(top: number, inset: number, width: number) {
    retainLongWrapAnchor(top, inset);
    if (longWrapAnchor?.row !== top && (wrapRows?.breaks.has(top) || wrapRows?.paragraphs.has(top))) {
      const slice = visualSliceAtY(top, verticalViewport.top);
      if (slice) wrapAnchor = { row: top, inset, source: slice.start };
    }
    wrapWidth = width;
    wrapCache.clear();
    longWrapCache.clear();
    contextualWrapCache.clear();
    windowedWrapCache = undefined;
    attemptedWindowedLines.clear();
    cancelLongWrap();
    wrapRows = softWrap ? new SoftRowIndex(snapshot.lines) : undefined;
  }

  function wrapWindow(text: TextWindow, top: number): { window: TextWindow; scrollTop?: number } {
    const width = input.clientWidth - 4;
    const anchor = wrapAnchor;
    const inset = anchor?.inset ?? verticalViewport.top - lineTop(top);
    wrapAnchor = undefined;
    if (!wrapRows || !softWrap || width <= 24) return { window: text };
    const breaks: SoftBreak[] = [];
    const folds: number[] = [];
    const stop = text.source(text.text.length);
    for (let line = text.first; line <= text.last; line++) {
      const span = snapshot.line(line);
      if (!span || span.start < text.start || span.end > stop) continue;
      const group = paragraphAt(line);
      if (group && (group.first !== line || group.end > stop)) continue;
      const context = currentCodeContext(span);
      const end = group?.end ?? contentEnd(span);
      if (end - span.start > MAX_WRAP_UNITS) continue;
      const installed = !group && wrapRows.breaks.get(line);
      if (installed) { breaks.push(...installed); continue; }
      const raw = snapshot.read({ start: span.start, end });
      if (!raw) continue;
      const endings: number[] = [], starts = [span.start];
      if (group) {
        for (let member = group.first; member < group.last; member++) {
          const row = snapshot.line(member)!;
          const ending = contentEnd(row);
          if (ending === row.end) break;
          endings.push(ending);
          starts.push(row.end);
        }
        if (endings.length !== group.last - group.first) continue;
      }
      const deferred = !group && raw.length > IMMEDIATE_WRAP_UNITS;
      let relative = context ? contextualWrapCache.get(line) : (deferred ? longWrapCache : wrapCache).get(raw);
      if (deferred && !relative) continue;
      if (!relative) {
        const display = group ? raw.replace(/\r?\n/g, " ") : raw;
        const indent = softWrap === "code" ? 2 : 0;
        const indentWidth = indent ? measureRow(" ".repeat(indent))(indent) : 0;
        const advance = measureRow(display);
        const rows = advance(display.length) <= width ? [] : snapshot.wrap(
          { start: span.start, end: context ? span.end : end },
          { width, kind: softWrap, indent: indentWidth, softEndings: endings, indexedCode: context }, source => {
          let previous = 0;
          return Array.from({ length: source.length + 1 }, (_, index) => {
            if (!index || isInsidePair(source, index)) return previous;
            previous = advance(Math.min(index, display.length));
            return previous;
          });
        });
        if (!rows) continue;
        relative = rows.slice(0, -1).map(row => ({ at: row.next - span.start, indent }));
        if (context) cacheContextualWrap(line, relative);
        else {
          if (wrapCache.size >= 512) wrapCache.delete(wrapCache.keys().next().value!);
          wrapCache.set(raw, relative);
        }
      }
      const authored = relative.map(point => ({ at: span.start + point.at, indent: point.indent }));
      breaks.push(...authored);
      if (group) {
        folds.push(...endings);
        wrapRows.addParagraph({ ...group, starts, breaks: authored });
        line = group.last;
      } else wrapRows.add(line, authored);
    }
    const grouped = wrapRows.paragraphs.get(top);
    const end = (grouped?.last ?? top) + 1;
    const rowTop = lineTop(top);
    const sourceY = anchor?.source === undefined ? undefined : visualSlice(top, anchor.source)?.y;
    const anchored = sourceY === undefined
      ? rowTop + Math.min(Math.max(0, inset), Math.max(0, layoutTop(end) - rowTop - 1))
      : sourceY + Math.max(0, inset) % ROW_HEIGHT;
    const window = text.projected(snapshot, breaks, folds);
    const firstVisible = paragraphAt(top)?.first ?? top;
    const mountedEnd = window.source(window.text.length);
    if (text.first < firstVisible && mountedEnd < stop) {
      const bottomY = anchored + Math.max(0, viewport.clientHeight - 1);
      const bottom = logicalAt(bottomY);
      const visibleEnd = visualSliceAtY(bottom, bottomY)?.end ?? mountedEnd;
      if (mountedEnd < visibleEnd) {
        const count = Math.max(bottom - firstVisible + 1, Math.ceil(viewport.clientHeight / ROW_HEIGHT)) + OVERSCAN;
        wrapAnchor = { row: top, inset: anchored - rowTop, source: visualSliceAtY(top, anchored)?.start };
        return wrapWindow(windowAt(snapshot, firstVisible, count), top);
      }
    }
    return { window, scrollTop: anchored };
  }

  function setSoftWrap(next?: SoftWrap) {
    requestedSoftWrap = next;
    if (softWrap === next || composing) return;
    const top = logicalAt(verticalViewport.top);
    const selection = selected();
    softWrap = next;
    pending = undefined;
    wrapAnchor = undefined;
    longWrapAnchor = undefined;
    wrapRows = next ? new SoftRowIndex(snapshot.lines) : undefined;
    wrapCache.clear();
    longWrapCache.clear();
    windowedWrapCache = undefined;
    attemptedWindowedLines.clear();
    cancelLongWrap();
    releaseCodeContext();
    updateScrollHeight();
    verticalViewport.top = lineTop(top);
    install(selection, true);
  }

  function selected(): Selection {
    return parked ?? sourceSelection(input.selectionStart, input.selectionEnd, input.selectionDirection);
  }

  function sourceSelection(start: number, end: number, direction: Selection["direction"]): Selection {
    const seam = start === end ? window.seam(start) : undefined;
    return {
      start: window.source(start),
      end: window.source(end),
      direction,
      upstream: seam && seam.offset > 0 && seam.start === start ? true : undefined,
    };
  }

  function install(selection: Selection, force = false, revealHorizontal = false) {
    const top = wrapAnchor?.row ?? logicalAt(verticalViewport.top);
    if (softWrap && input.clientWidth - 4 !== wrapWidth) {
      wrapAnchor ??= { row: top, inset: verticalViewport.top - lineTop(top) };
      resetWrapMetrics(top, wrapAnchor.inset, input.clientWidth - 4);
    }
    const visible = Math.ceil(viewport.clientHeight / ROW_HEIGHT);
    requestCodeWindow(top, visible);
    const caret = selection.direction === "backward" ? selection.start : selection.end;
    const row = snapshot.lineAt(caret);
    const visibleCaret = row !== undefined && row >= top && lineTop(row) < verticalViewport.top + viewport.clientHeight ? row : undefined;
    const bottom = logicalAt(verticalViewport.top + Math.max(0, viewport.clientHeight - 1));
    const wrappedRow = softWrap ? firstWindowedLine(top, bottom) : undefined;
    if (wrappedRow !== undefined) {
      wrapAnchor = undefined;
      clearHorizontal();
      installVerticalSlice(selection, wrappedRow, top, visible, force, revealHorizontal && row === wrappedRow);
      prepareVisibleLongWrap(window, logicalAt(verticalViewport.top));
      return;
    }
    const hadVerticalSlice = verticalSlice !== undefined;
    verticalSlice = undefined;
    force ||= hadVerticalSlice;
    const activeRow = (revealHorizontal || hadVerticalSlice) && visibleCaret !== undefined ? visibleCaret
      : horizontal && horizontal.row >= top && horizontal.row < top + visible ? horizontal.row
      : firstOversizedLine(visibleCaret === window.first ? visibleCaret : top,
        Math.min(top + visible, logicalAt(verticalViewport.top + Math.max(0, viewport.clientHeight - 1)) + 1));
    const activeLine = activeRow === undefined ? undefined : snapshot.line(activeRow);
    if (activeRow !== undefined && activeLine && activeLine.end - activeLine.start > MAX_WINDOW_UNITS) {
      wrapAnchor = undefined;
      const reading = hadVerticalSlice && longWrapAnchor?.row === activeRow && longWrapAnchor.caret === undefined
        ? longWrapAnchor.offset : undefined;
      const shown = reading === undefined ? selection : { start: reading, end: reading, direction: "none" as const };
      installHorizontal(shown, activeRow, activeLine, top, visible, force,
        reading !== undefined || (revealHorizontal || hadVerticalSlice) && row === activeRow);
      if (reading !== undefined) setWindowSelection(selection);
      if (longWrapAnchor && longWrapAnchor.fallbackTop === undefined) longWrapAnchor.fallbackTop = verticalViewport.top;
      prepareWindowedLine(activeRow, activeLine);
      return;
    }
    if (horizontal) { clearHorizontal(); force = true; }
    let first = Math.max(0, top - OVERSCAN);
    let last = Math.min(snapshot.lines - 1, first + visible + 2 * OVERSCAN);
    first = paragraphAt(first)?.first ?? first;
    last = paragraphAt(last)?.last ?? last;
    if (!force && (window.first === 0 || top > window.first + 4)
      && (window.last === snapshot.lines - 1 || top + visible + 4 <= window.last)) {
      prepareVisibleLongWrap(window, top);
      return;
    }
    const previous = window;
    const pinnedRight = previous.start > (snapshot.line(previous.first)?.start ?? previous.start)
      && input.scrollLeft + input.clientWidth >= input.scrollWidth - 2;
    const focus = row !== undefined && row >= top && row <= top + visible ? { row, offset: caret } : undefined;
    const next = windowAt(snapshot, first, last - first + 1, paragraphAt(top)?.first ?? top, focus, !!softWrap);
    const wrapped = softWrap ? wrapWindow(next, top) : undefined;
    window = wrapped?.window ?? next;
    updateScrollHeight();
    setNativeTop(lineTop(window.first));
    input.style.height = `${Math.max(viewport.clientHeight, layoutTop(window.last + 1) - lineTop(window.first))}px`;
    if (input.value !== window.text) input.value = window.text;
    setWindowSelection(selection);
    if (wrapped?.scrollTop !== undefined && verticalViewport.top !== wrapped.scrollTop) {
      verticalViewport.top = wrapped.scrollTop;
    }
    if (softWrap && revealHorizontal && row !== undefined) {
      const y = visualSlice(row, caret, selection.upstream)?.y ?? lineTop(row);
      if (y < verticalViewport.top) verticalViewport.top = y;
      else if (y + ROW_HEIGHT > verticalViewport.top + viewport.clientHeight) {
        verticalViewport.top = y + ROW_HEIGHT - viewport.clientHeight;
      }
    }
    if (pinnedRight && window.first === previous.first && !parked) input.scrollLeft = input.scrollWidth;
    // The textarea's old visual height can still keep the scrollbar alive
    // until its fallback text and height are installed.
    if (longWrapAnchor && longWrapAnchor.fallbackTop === undefined) longWrapAnchor.fallbackTop = verticalViewport.top;
    prepareVisibleLongWrap(window, logicalAt(verticalViewport.top));
  }

  function clearHorizontal() {
    if (!horizontal) return;
    horizontal = undefined;
    spacer.style.width = "";
    input.style.left = "";
    input.style.width = "";
    input.classList.remove("rust-editor-field--horizontal");
    viewport.scrollLeft = 0;
    input.scrollLeft = 0;
  }

  function firstWindowedLine(top: number, bottom: number) {
    for (let row = top; row <= bottom; row++) {
      if (attemptedWindowedLines.has(row) && wrapRows?.breaks.has(row)) return row;
    }
    return undefined;
  }

  function installVerticalSlice(selection: Selection, row: number, top: number, visible: number, force: boolean, reveal: boolean) {
    const line = snapshot.line(row)!;
    const layout = wrapRows!;
    const breaks = layout.breaks.get(row)!;
    const rowTop = layoutTop(row);
    updateScrollHeight();
    if (reveal) {
      const caret = selection.direction === "backward" ? selection.start : selection.end;
      const y = visualSlice(row, caret, selection.upstream)!.y;
      if (y < verticalViewport.top || y + ROW_HEIGHT > verticalViewport.top + viewport.clientHeight) {
        verticalViewport.top = Math.max(rowTop, y - viewport.clientHeight + ROW_HEIGHT);
      }
    }
    const part = Math.max(0, Math.min(breaks.length, Math.floor((verticalViewport.top - rowTop) / ROW_HEIGHT)));
    const firstPart = Math.max(0, part - OVERSCAN);
    const lastPart = Math.min(breaks.length, part + visible + OVERSCAN);
    if (!force && verticalSlice?.row === row && verticalViewport.top >= verticalSlice.y
      && verticalViewport.top + viewport.clientHeight <= verticalSlice.y + input.clientHeight
      && (verticalSlice.firstPart === 0 || part >= verticalSlice.firstPart + 4)
      && (verticalSlice.lastPart === breaks.length || part + visible + 4 <= verticalSlice.lastPart)) return;
    const first = firstPart > 0 ? row : top;
    const start = breaks[firstPart - 1]?.at ?? snapshot.line(first)!.start;
    const following = Math.min(snapshot.lines - 1, row + visible);
    let end = breaks[lastPart]?.at ?? Math.min(snapshot.line(following)!.end, line.end + 2048);
    if (lastPart === breaks.length) {
      const throughY = verticalViewport.top + (visible + OVERSCAN) * ROW_HEIGHT - 1;
      const through = logicalAt(throughY);
      for (let next = row + 1; next <= through; next++) {
        if (!layout.breaks.has(next) && !layout.paragraphs.has(next)) continue;
        const tail = visualSliceAtY(next, throughY);
        if (tail) end = Math.max(end, tail.end);
      }
    }
    const boundedEnd = Math.min(end, start + MAX_WINDOW_UNITS);
    const y = firstPart > 0 ? rowTop + firstPart * ROW_HEIGHT : lineTop(first);
    const raw = readWindow(snapshot, first, start, boundedEnd);
    const projected: SoftBreak[] = [];
    const folds: number[] = [];
    for (let current = raw.first; current <= raw.last; current++) {
      const paragraph = layout.paragraphs.get(current);
      if (paragraph && paragraph.first !== current) continue;
      const points = paragraph?.breaks ?? layout.breaks.get(current);
      if (points) projected.push(...points.slice(wrappedPart(points, start), wrappedPart(points, boundedEnd - 1)));
      if (paragraph) {
        for (let member = current; member < Math.min(paragraph.last, raw.last); member++) {
          folds.push(contentEnd(snapshot.line(member)!));
        }
        current = paragraph.last;
      }
    }
    window = raw.projected(snapshot, projected, folds, breaks[firstPart - 1]?.indent ?? 0);
    const mountedEnd = window.source(window.text.length);
    verticalSlice = { row, firstPart, lastPart: Math.min(lastPart, wrappedPart(breaks, mountedEnd)), y };
    setNativeTop(y);
    input.style.height = `${Math.max(ROW_HEIGHT, (window.text.split("\n").length) * ROW_HEIGHT)}px`;
    if (input.value !== window.text) input.value = window.text;
    setWindowSelection(selection);
  }

  function firstOversizedLine(start: number, end: number): number | undefined {
    for (let line = start; line < Math.min(end, snapshot.lines); line++) {
      const range = snapshot.line(line);
      if (range && range.end - range.start > MAX_WINDOW_UNITS) return line;
    }
    return undefined;
  }

  function installHorizontal(selection: Selection, row: number, line: Span, top: number, visible: number, force: boolean, reveal: boolean) {
    if (columnWidth === undefined) {
      measure.textContent = "0".repeat(256);
      columnWidth = measure.getBoundingClientRect().width / 256 || 8;
    }
    const width = viewport.clientWidth;
    const end = contentEnd(line);
    const logicalWidth = (end - line.start) * columnWidth + 4;
    const physicalWidth = Math.ceil(Math.min(MAX_SCROLL_WIDTH, Math.max(width, logicalWidth)));
    const scale = Math.max(1, (logicalWidth - width) / Math.max(1, physicalWidth - width));
    const sameRow = horizontal?.row === row;
    const previousX = sameRow ? viewport.scrollLeft * (horizontal?.scale ?? scale) : 0;
    spacer.style.width = `${physicalWidth}px`;
    updateScrollHeight();
    input.classList.add("rust-editor-field--horizontal");
    if (!sameRow || reveal) {
      let x = previousX;
      if (reveal) {
        const caret = selection.direction === "backward" ? selection.start : selection.end;
        const newX = Math.max(0, Math.min(end, caret) - line.start) * columnWidth;
        x = Math.min(x, newX);
        x = Math.max(x, newX - width + 4);
      }
      viewport.scrollLeft = Math.max(0, Math.min(physicalWidth - width, x / scale));
    }
    const position = viewport.scrollLeft;
    const x = position * scale;
    const column = Math.min(end - line.start, Math.floor(x / columnWidth));
    const keepLeadingRows = !softWrap && row > top && x < width;
    const local = line.start + column - window.start;
    const visibleUnits = Math.ceil(width / columnWidth);
    const leadingSafe = local > 256 || window.start === line.start;
    const trailingSafe = local + visibleUnits + 256 < window.text.length || window.source(window.text.length) >= end;
    if (force || !sameRow || window.first !== (keepLeadingRows ? top : row)
      || local < 0 || local > window.text.length || !leadingSafe || !trailingSafe) {
      if (keepLeadingRows) window = windowAt(snapshot, top, visible + OVERSCAN);
      else {
        const start = line.start + Math.max(0, Math.min(column - (HORIZONTAL_WINDOW_UNITS >>> 1), end - line.start - HORIZONTAL_WINDOW_UNITS));
        const boundary = snapshot.lineAt(start) === undefined ? start + 1 : start;
        window = readWindow(snapshot, row, boundary, Math.min(line.end, boundary + HORIZONTAL_WINDOW_UNITS));
      }
      if (input.value !== window.text) input.value = window.text;
      setWindowSelection(selection);
    }
    input.style.left = `${position}px`;
    setNativeTop(lineTop(window.first));
    input.style.width = `${width}px`;
    input.style.height = `${viewport.clientHeight}px`;
    const startX = Math.max(0, window.start - line.start) * columnWidth;
    input.scrollLeft = Math.max(0, x - startX);
    horizontal = { row, scale, startX, position, nativeLeft: input.scrollLeft };
  }

  function nativeHorizontalScroll() {
    if (detached || !horizontal || composing || Math.abs(input.scrollLeft - horizontal.nativeLeft) < 1) return;
    if (parked) {
      input.scrollLeft = horizontal.nativeLeft;
      return;
    }
    viewport.scrollLeft = (horizontal.startX + input.scrollLeft) / horizontal.scale;
  }

  function setWindowSelection(selection: Selection) {
    if (selectionGroup && !sameGroupPrimary(selectionGroup, selection)) clearSelectionGroup();
    const collapsed = selection.start === selection.end;
    const upstream = collapsed && selection.upstream && selection.start > window.start;
    const start = window.local(selection.start, upstream);
    const end = collapsed ? start : window.local(selection.end, true);
    parked = start === undefined || end === undefined ? selection : undefined;
    const clip = (offset: number) => offset <= window.start ? 0
      : offset >= window.source(window.text.length) ? window.text.length : window.local(offset - 1) ?? 0;
    input.setSelectionRange(start ?? clip(selection.start), end ?? clip(selection.end), selection.direction);
    scheduleCarets();
  }

  function scheduleCarets() {
    if (detached || (!selectionGroup && !presence && !buffer.publishCaret) || caretFrame !== undefined) return;
    caretFrame = requestAnimationFrame(() => {
      caretFrame = undefined;
      if (hasCaret && !composing) {
        const selection = selected();
        buffer.publishCaret?.(snapshot, selection.direction === "backward" ? selection.start : selection.end);
      }
      paintCarets();
      paintSelectionGroup();
    });
  }

  function paintSelectionGroup() {
    if (input.value !== window.text) return;
    const group = activeSelectionGroup();
    if (!group) return;
    const marks = document.createDocumentFragment();
    const top = verticalViewport.top;
    const bottom = top + viewport.clientHeight;
    for (const [index, range] of group.ranges.entries()) {
      if (index === group.primary) continue;
      const row = snapshot.lineAt(range.start);
      if (row === undefined) continue;
      const first = visualSlice(row, range.start);
      if (!first || first.y >= bottom) continue;
      if (range.start === range.end) {
        paint(range);
        continue;
      }
      for (let y = Math.max(first.y, top); y < bottom;) {
        const part = visualSliceAtY(logicalAt(y), y);
        if (!part || part.start >= range.end) break;
        const start = Math.max(part.start, range.start), end = Math.min(part.end, range.end);
        if (start < end) paint({ start, end });
        y = Math.max(y + 1, part.y + ROW_HEIGHT);
      }
    }
    groupMarks.replaceChildren(marks);

    function paint(range: Span) {
      const rect = sourceInlineRect(range);
      if (!rect) return;
      const marker = document.createElement("span");
      marker.className = "rust-editor-secondary-selection";
      marker.dataset.kind = range.start === range.end ? "caret" : "range";
      marker.style.width = `${Math.max(2, rect.width)}px`;
      marker.style.transform = `translate(${rect.x + viewport.scrollLeft}px, ${rect.y + viewport.scrollTop}px)`;
      marks.append(marker);
    }
  }

  function paintCarets() {
    if (!presence) return;
    const visible = new Set<number>();
    const top = verticalViewport.top;
    const bottom = top + viewport.clientHeight;
    for (const { client, offset } of buffer.remoteCarets?.() ?? []) {
      const row = snapshot.lineAt(offset);
      const part = row === undefined ? undefined : visualSlice(row, offset);
      if (!part || part.y + ROW_HEIGHT <= top || part.y >= bottom) continue;
      const start = nativePartStart(Math.max(part.start, window.start), part.continuation);
      const end = window.local(offset);
      if (start === undefined || end === undefined) continue;
      const next = window.text.indexOf("\n", start);
      const text = window.text.slice(start, next < 0 ? undefined : next);
      const node = document.createTextNode(text || "\u200b");
      measure.replaceChildren(node);
      const hit = document.createRange();
      hit.setStart(node, Math.min(end - start, node.length));
      hit.collapse(true);
      const x = hit.getBoundingClientRect().left - measure.getBoundingClientRect().left + 2 - input.scrollLeft;
      if (x < 0 || x >= viewport.clientWidth) continue;
      visible.add(client);
      let marker = markers.get(client);
      if (!marker) {
        marker = document.createElement("span");
        marker.className = "rust-editor-peer-caret";
        marker.style.backgroundColor = `hsl(${client % 360} 85% 48%)`;
        presence.append(marker);
        markers.set(client, marker);
      }
      marker.dataset.offset = String(offset);
      marker.style.transform = `translate(${x + (horizontal?.position ?? 0)}px, ${nativeY(part.y)}px)`;
    }
    for (const [client, marker] of markers) {
      if (visible.has(client)) continue;
      marker.remove();
      markers.delete(client);
    }
  }

  const activateCaret = () => { hasCaret = true; scheduleCarets(); };
  const releaseCarets = buffer.observeCarets?.(scheduleCarets);

  function scroll() {
    if (detached) return;
    rebaseNativeTop();
    interaction++;
    if (!composing) install(selected());
    else if (horizontal && viewport.scrollLeft !== horizontal.position) viewport.scrollLeft = horizontal.position;
    if (drag?.anchor !== undefined) scheduleDrag();
    scheduleCarets();
  }

  function resize() {
    if (detached || composing) return;
    const width = fontProbe.getBoundingClientRect().width;
    if (width !== fontProbeWidth) {
      fontProbeWidth = width;
      columnWidth = undefined;
      sliceAdvances.clear();
      if (softWrap) {
        const row = logicalAt(verticalViewport.top);
        wrapAnchor = { row, inset: verticalViewport.top - lineTop(row) };
        resetWrapMetrics(row, wrapAnchor.inset, input.clientWidth - 4);
      }
    }
    install(selected(), true);
  }

  function pointer(event: PointerEvent) {
    clearSelectionGroup();
    historyRun = undefined;
    interaction++;
    parked = undefined;
    verticalGoal = undefined;
    if (!composing && event.pointerType === "mouse" && event.button === 0
      && !event.shiftKey && !event.metaKey && !event.ctrlKey && !event.altKey) {
      drag = { id: event.pointerId, x: event.clientX, y: event.clientY };
    }
  }

  function dragMove(event: PointerEvent) {
    if (!drag || drag.id !== event.pointerId || !(event.buttons & 1)) return;
    drag.x = event.clientX;
    drag.y = event.clientY;
    if (drag.anchor === undefined) {
      const top = viewport.getBoundingClientRect().top;
      if (drag.y >= top && drag.y < top + viewport.clientHeight) return;
      const native = selected();
      drag.anchor = native.direction === "backward" ? native.end : native.start;
      input.setPointerCapture(event.pointerId);
    }
    event.preventDefault();
    scheduleDrag();
  }

  function suppressNativeDrag(event: MouseEvent) {
    if (drag?.anchor !== undefined) event.preventDefault();
  }

  function dragStop(event: PointerEvent) {
    if (!drag || drag.id !== event.pointerId) return;
    if (drag.anchor !== undefined && event.type === "pointerup") {
      placeDrag(drag, viewport.getBoundingClientRect().top);
      event.preventDefault();
    }
    cancelDrag();
  }

  function cancelDrag() {
    const id = drag?.id;
    drag = undefined;
    if (dragFrame !== undefined) cancelAnimationFrame(dragFrame);
    dragFrame = undefined;
    if (id !== undefined && input.hasPointerCapture(id)) input.releasePointerCapture(id);
  }

  function scheduleDrag() {
    if (dragFrame !== undefined) return;
    dragFrame = requestAnimationFrame(() => {
      dragFrame = undefined;
      if (drag?.anchor === undefined) return;
      const top = viewport.getBoundingClientRect().top;
      const before = verticalViewport.top;
      const overflow = drag.y - Math.max(top, Math.min(top + viewport.clientHeight - 1, drag.y));
      if (overflow) verticalViewport.top += Math.sign(overflow) * Math.min(144, ROW_HEIGHT + Math.abs(overflow));
      install(selected());
      placeDrag(drag, top);
      if (verticalViewport.top !== before) scheduleDrag();
    });
  }

  function placeDrag(active: NonNullable<typeof drag>, top: number) {
    const anchor = active.anchor;
    if (anchor === undefined) return;
    const relative = Math.min(viewport.clientHeight - 1, Math.max(0, active.y - top));
    const y = verticalViewport.top + relative;
    const row = Math.min(snapshot.lines - 1, logicalAt(y));
    const focus = hitOffset(row, active.x, y);
    if (focus === undefined) return;
    setWindowSelection({ start: Math.min(anchor, focus), end: Math.max(anchor, focus), direction: focus < anchor ? "backward" : "forward" });
  }

  // Hover reads the same visible row as pointer selection. Coordinates outside
  // the mounted source viewport have no authored position.
  function sourceOffsetAtPoint(clientX: number, clientY: number) {
    if (detached || composing) return;
    const rect = viewport.getBoundingClientRect();
    const x = clientX - rect.left, y = clientY - rect.top;
    if (x < 0 || x >= viewport.clientWidth || y < 0 || y >= viewport.clientHeight) return;
    const logicalY = verticalViewport.top + y;
    return hitOffset(logicalAt(logicalY), clientX, logicalY);
  }

  function hitOffset(row: number, clientX: number, clientY: number): number | undefined {
    const part = visualSliceAtY(row, clientY);
    if (!part) return undefined;
    const start = nativePartStart(Math.max(part.start, window.start), part.continuation);
    const end = window.local(Math.min(part.end, window.source(window.text.length)), true);
    if (start === undefined || end === undefined || start > end) return undefined;
    const text = window.text.slice(start, end);
    const x = clientX - input.getBoundingClientRect().left + input.scrollLeft - parseFloat(view.getComputedStyle(input).paddingLeft);
    return window.source(start + offsetAtX(text, x));
  }

  function measureRow(text: string, surface = measure): (offset: number) => number {
    const node = document.createTextNode(text);
    surface.replaceChildren(node);
    const range = document.createRange();
    const origin = surface.getBoundingClientRect().left;
    return (offset: number) => {
      range.setStart(node, offset);
      range.collapse(true);
      return range.getBoundingClientRect().left - (surface === wrapMeasure ? surface.getBoundingClientRect().left : origin);
    };
  }

  function offsetAtX(text: string, x: number): number {
    if (!text || x <= 0) return 0;
    const position = measureRow(text);
    let low = 0;
    let high = text.length;
    while (low < high) {
      const mid = (low + high) >>> 1;
      if (position(mid) < x) low = mid + 1;
      else high = mid;
    }
    if (low > 0 && x - position(low - 1) <= position(low) - x) low--;
    const needsCluster = low > 0 && low < text.length
      && (text.charCodeAt(low) >= 0x300 || text.charCodeAt(low - 1) >= 0x300);
    const cluster = needsCluster ? graphemes?.segment(text).containing(low) : undefined;
    if (cluster && cluster.index < low) {
      const end = cluster.index + cluster.segment.length;
      low = x - position(cluster.index) <= position(end) - x ? cluster.index : end;
    } else if (isInsidePair(text, low)) low++;
    return low;
  }

  function reveal() {
    if (!parked) return;
    const selection = parked;
    const caret = selection.direction === "backward" ? selection.start : selection.end;
    const line = snapshot.lineAt(caret);
    if (line === undefined) return;
    verticalViewport.top = lineTop(line);
    install(selection, true, true);
  }

  // The native document shortcuts target the whole text. A textarea can
  // handle them itself when it contains the entire source. Otherwise keep
  // the selection anchor in source coordinates and reveal its new end.
  function goToDocumentBoundary(event: KeyboardEvent): boolean {
    if (composing || event.isComposing || event.altKey || event.ctrlKey === event.metaKey) return false;
    const navigator = input.ownerDocument.defaultView?.navigator;
    const apple = /Mac|iPhone|iPad|iPod/.test(navigator?.platform ?? "");
    const startKey = apple ? "ArrowUp" : "Home";
    const endKey = apple ? "ArrowDown" : "End";
    if ((apple ? !event.metaKey : !event.ctrlKey) || (event.key !== startKey && event.key !== endKey)) return false;
    if (!parked && window.start === 0 && window.source(window.text.length) === snapshot.length) return false;
    const toStart = event.key === startKey;
    const edge = toStart ? 0 : snapshot.length;
    const prior = selected();
    let anchor = edge;
    let direction: Selection["direction"] = "none";
    if (event.shiftKey) {
      // On Apple platforms Blink and WebKit grow an existing selection
      // from the requested edge and preserve its direction. Gecko keeps
      // the keyboard anchor when crossing the original caret.
      const extendEdge = apple && !navigator?.userAgent.includes("Firefox/") && prior.start !== prior.end;
      anchor = extendEdge ? (toStart ? prior.end : prior.start) : (prior.direction === "backward" ? prior.end : prior.start);
      direction = extendEdge && prior.direction !== "none" ? prior.direction
        : edge < anchor ? "backward" : edge > anchor ? "forward" : "none";
    }
    verticalGoal = undefined;
    showSelection({ start: Math.min(anchor, edge), end: Math.max(anchor, edge), direction }, true);
    return true;
  }

  function key(event: KeyboardEvent) {
    if (selectionGroup && /^(Arrow|Home$|End$|Page|Escape$|Tab$)/.test(event.key)) clearSelectionGroup();
    if (!geckoHistory && /^(Arrow|Home$|End$|Page|Escape$|Tab$)/.test(event.key)) historyRun = undefined;
    interaction++;
    if (goToDocumentBoundary(event)) {
      event.preventDefault();
      return;
    }
    const extendingVertically = !composing && !event.isComposing && event.shiftKey
      && !event.altKey && !event.metaKey && !event.ctrlKey
      && (event.key === "ArrowUp" || event.key === "ArrowDown");
    if (extendingVertically) {
      if (extendVertically(event.key === "ArrowDown")) event.preventDefault();
      return;
    }
    if (!["Shift", "Control", "Alt", "Meta"].includes(event.key)) verticalGoal = undefined;
    if (!composing && !event.isComposing && !event.altKey && (event.metaKey || event.ctrlKey)) {
      const key = event.key.toLowerCase();
      const backward = key === "z" && !event.shiftKey;
      if (key === "z" || (key === "y" && event.ctrlKey && !event.shiftKey)) {
        event.preventDefault();
        replay(backward);
        return;
      }
      if (key === "a" && !event.shiftKey) {
        event.preventDefault();
        setWindowSelection({ start: 0, end: snapshot.length, direction: "forward" });
        return;
      }
      if (["c", "x", "v"].includes(key)) return; // Clipboard events own these commands.
    }
    if (selectionGroup && !composing && !event.isComposing && !event.altKey && !event.metaKey &&
      !event.ctrlKey && (event.key === "Backspace" || event.key === "Delete")) {
      event.preventDefault();
      editSelectionGroup("", event.key === "Backspace" ? -1 : 1);
      return;
    }
    if (parked && parked.start !== parked.end) {
      if (!composing && !event.isComposing && !event.shiftKey && !event.altKey && !event.metaKey && !event.ctrlKey) {
        if (event.key === "Backspace" || event.key === "Delete") {
          event.preventDefault();
          replaceSelection(parked, "", undefined,
            event.key === "Backspace" ? "deleteContentBackward" : "deleteContentForward");
        } else if (["ArrowLeft", "ArrowRight", "Home", "End"].includes(event.key)) {
          event.preventDefault();
          const offset = event.key === "ArrowLeft" || event.key === "Home" ? parked.start : parked.end;
          showSelection({ start: offset, end: offset, direction: "none" }, true);
        }
      }
      return;
    }
    if (parked) {
      reveal();
      if (parked) { event.preventDefault(); return; }
    }
    if (softWrap && !composing && !event.isComposing && !event.shiftKey
      && !event.altKey && !event.metaKey && !event.ctrlKey && input.selectionStart === input.selectionEnd
      && (event.key === "ArrowLeft" || event.key === "ArrowRight")) {
      const offset = input.selectionStart;
      const seam = window.seam(offset);
      const next = seam && (event.key === "ArrowLeft" ? seam.start : seam.end);
      if (next !== undefined && next !== offset) {
        event.preventDefault();
        input.setSelectionRange(next, next);
        scheduleCarets();
        return;
      }
    }
    if (composing || event.shiftKey || event.altKey || event.metaKey || event.ctrlKey
      || (event.key !== "Home" && event.key !== "End")) return;
    const selection = selected();
    const row = snapshot.lineAt(selection.direction === "backward" ? selection.start : selection.end);
    const line = row === undefined ? undefined : snapshot.line(row);
    if (row === undefined || !line || line.end - line.start <= MAX_WINDOW_UNITS) return;
    const destination = event.key === "End" ? contentEnd(line) : line.start;
    event.preventDefault();
    verticalViewport.top = lineTop(row);
    install({ start: destination, end: destination, direction: "none" }, true, true);
    if (!horizontal) input.scrollLeft = event.key === "End" ? input.scrollWidth : 0;
  }

  function contentEnd(line: Span): number {
    const { start, end } = line;
    if (end === start || snapshot.read({ start: end - 1, end }) !== "\n") return end;
    return end - (end - start > 1 && snapshot.read({ start: end - 2, end }) === "\r\n" ? 2 : 1);
  }

  function sourceRowText(line: Span, end: number): string | undefined {
    if (end - line.start > MAX_WINDOW_UNITS) return undefined;
    return snapshot.read({ start: line.start, end })?.replace(/\r/g, "\u240d");
  }

  function extendVertically(down: boolean): boolean {
    const selection = selected();
    const backward = selection.direction === "backward";
    const focus = backward ? selection.start : selection.end;
    const anchor = backward ? selection.end : selection.start;
    const row = snapshot.lineAt(focus);
    const line = row === undefined ? undefined : snapshot.line(row);
    if (row === undefined || !line) return false;
    if (wrapRows && !parked) {
      const local = backward ? input.selectionStart : input.selectionEnd;
      const nativeText = window.text.slice(0, local);
      const y = (verticalSlice?.y ?? lineTop(window.first)) + (nativeText.match(/\n/g)?.length ?? 0) * ROW_HEIGHT;
      const targetY = y + (down ? ROW_HEIGHT : -ROW_HEIGHT);
      const targetRow = logicalAt(Math.max(0, targetY));
      if (targetY >= verticalViewport.top && targetY + ROW_HEIGHT <= verticalViewport.top + viewport.clientHeight) {
        return false; // Native textarea already contains those visual lines.
      }
      const x = verticalGoal?.x ?? (() => {
        const start = nativeText.lastIndexOf("\n") + 1;
        return local === start ? 0 : measureRow(window.text.slice(start, local))(local - start);
      })();
      verticalGoal = { x, column: focus - line.start, inSource: true };
      if (targetY < 0 || targetY >= lineTop(snapshot.lines)) {
        const edge = down ? snapshot.length : 0;
        showSelection({ start: Math.min(anchor, edge), end: Math.max(anchor, edge), direction: down ? "forward" : "backward" }, true);
        return true;
      }
      const inset = targetY - lineTop(targetRow);
      verticalViewport.top = down ? targetY + ROW_HEIGHT - viewport.clientHeight : targetY;
      install(selection, true);
      const left = input.getBoundingClientRect().left + 2 - input.scrollLeft;
      const target = hitOffset(targetRow, left + x, lineTop(targetRow) + inset);
      if (target === undefined) return false;
      setWindowSelection({ start: Math.min(anchor, target), end: Math.max(anchor, target),
        direction: target < anchor ? "backward" : "forward" });
      return true;
    }
    if (!verticalGoal) {
      const column = focus - line.start;
      const text = sourceRowText(line, contentEnd(line));
      const x = text === undefined ? undefined : text.length ? measureRow(text)(Math.min(column, text.length)) : 0;
      verticalGoal = { column, x, inSource: false };
    }
    const nextRow = row + (down ? 1 : -1);
    const nextLine = nextRow >= 0 && nextRow < snapshot.lines ? snapshot.line(nextRow) : undefined;
    const top = verticalViewport.top;
    const bottom = top + viewport.clientHeight;
    if (nextLine && !parked && !verticalGoal.inSource && lineTop(nextRow) >= top
      && lineTop(nextRow + 1) <= bottom && window.local(nextLine.start) !== undefined
      && window.local(contentEnd(nextLine)) !== undefined) return false;

    verticalGoal.inSource = true;
    let target = down ? snapshot.length : 0;
    if (nextLine) {
      const end = contentEnd(nextLine);
      const text = verticalGoal.x === undefined ? undefined : sourceRowText(nextLine, end);
      target = text === undefined ? Math.min(end, nextLine.start + verticalGoal.column)
        : nextLine.start + offsetAtX(text, verticalGoal.x!);
      // The source-column fallback must still land on a scalar boundary.
      if (snapshot.lineAt(target) === undefined) target--;
    }
    const targetRow = nextLine ? nextRow : down ? snapshot.lines - 1 : 0;
    if (lineTop(targetRow) < top) verticalViewport.top = lineTop(targetRow);
    else if (lineTop(targetRow + 1) > bottom) verticalViewport.top = lineTop(targetRow + 1) - viewport.clientHeight;
    install({ start: Math.min(anchor, target), end: Math.max(anchor, target), direction: target < anchor ? "backward" : "forward" }, true, true);
    return true;
  }

  function beginNativeMove() {
    endNativeMove();
    if (composing || parked) return;
    const before = selected();
    if (before.start === before.end) return;
    const text = snapshot.read(before);
    if (text) nativeMove = { base: snapshot, before, text, landed: false };
  }

  function landNativeMove(event: DragEvent) {
    if (!nativeMove) return;
    nativeMove.landed = true;
    if (input.readOnly || composing || nativeMove.base !== snapshot) {
      nativeMove.refused = true;
      event.preventDefault();
    }
  }

  function endNativeMove() {
    const move = nativeMove;
    nativeMove = undefined;
    if (move?.deletion && input.value !== window.text) {
      install(move.base === snapshot ? move.before : selected(), true);
    }
  }

  function stageNativeMove(event: InputEvent): boolean {
    const move = nativeMove;
    if (!move?.landed || (event.inputType !== "deleteByDrag" && event.inputType !== "insertFromDrop")) return false;
    // A copy drop never stages a deletion and follows the ordinary browser path.
    if (!move.refused && event.inputType === "insertFromDrop" && !move.deletion) return false;
    pending = undefined;
    if (!move.refused && move.base === snapshot && !input.readOnly && !composing) {
      const range = { start: input.selectionStart, end: input.selectionEnd };
      if (event.inputType === "deleteByDrag" && input.value === window.text
        && window.source(range.start) === move.before.start && window.source(range.end) === move.before.end) {
        const value = window.text.slice(0, range.start) + window.text.slice(range.end);
        move.deletion = { window, range, value };
        return true;
      }
      if (event.inputType === "insertFromDrop" && move.deletion?.window === window
        && move.deletion.value === input.value && range.start === range.end) {
        move.insertion = range.start;
        return true;
      }
    }
    move.refused = true;
    event.preventDefault();
    return true;
  }

  function observeNativeMove(kind?: string): boolean {
    const move = nativeMove;
    if (!move?.landed || (kind !== "deleteByDrag" && kind !== "insertFromDrop")) return false;
    const deletion = move.deletion;
    if (!move.refused && kind === "insertFromDrop" && !deletion) return false;
    if (kind === "deleteByDrag" && deletion && !move.refused && input.value === deletion.value) return true;
    const at = move.insertion;
    const length = deletion ? input.value.length - deletion.value.length : 0;
    if (!move.refused && deletion && at !== undefined && move.base === snapshot && deletion.window === window
      && length > 0 && input.value.slice(0, at) === deletion.value.slice(0, at)
      && input.value.slice(at + length) === deletion.value.slice(at)) {
      // The browser computed its insertion caret after changing the textarea.
      // Translate it through the original window and move the authored bytes.
      const destination = window.source(at + (at >= deletion.range.start ? deletion.range.end - deletion.range.start : 0));
      const { before, text } = move;
      if (destination < before.start || destination > before.end) {
        const first = destination < before.start ? destination : destination - text.length;
        const last = first + text.length;
        const after = { start: input.selectionStart === at ? first : last,
          end: input.selectionEnd === at ? first : last, direction: input.selectionDirection };
        const changes = [{ at: before.start, removed: text, inserted: "" },
          { at: destination, removed: "", inserted: text }].sort((a, b) => a.at - b.at);
        nativeMove = undefined;
        commit({ changes, before, after }, true);
        return true;
      }
    }
    move.refused = true;
    if (input.value !== window.text) install(move.base === snapshot ? move.before : selected(), true);
    return true;
  }

  function beforeInput(event: InputEvent) {
    // WebKit can delete its selected draft before dispatching compositionstart.
    // Retain the original window range before that native deletion happens.
    if (event.isComposing) compositionStart();
    if (composing) return;
    if (stageNativeMove(event)) return;
    if (!composing && (event.inputType === "historyUndo" || event.inputType === "historyRedo")) {
      if (event.cancelable) {
        event.preventDefault();
        replay(event.inputType === "historyUndo");
      } else {
        pending = { ...selected(), kind: event.inputType };
      }
      return;
    }
    if (selectionGroup) {
      const kind = event.inputType;
      const typing = kind === "insertText" || kind === "insertLineBreak" || kind === "insertParagraph";
      const deleting = kind === "deleteContentBackward" || kind === "deleteContentForward";
      if (event.cancelable && (deleting || typing && (kind !== "insertText" || event.data !== null))) {
        event.preventDefault();
        pending = undefined;
        editSelectionGroup(deleting ? "" : kind === "insertText" ? event.data! : "\n",
          deleting ? kind === "deleteContentBackward" ? -1 : 1 : undefined);
        return;
      }
      if (!typing && !deleting) clearSelectionGroup();
    }
    if (parked && parked.start !== parked.end) {
      pending = undefined;
      if (!event.cancelable || composing || event.isComposing) return;
      event.preventDefault();
      replaceOutsideWindow(parked, event);
      return;
    }
    const wasParked = parked !== undefined;
    reveal();
    if (composing) return;
    if (event.cancelable && !event.isComposing && !input.readOnly
      && event.inputType === "insertText" && event.data !== null
      && input.value.length - (input.selectionEnd - input.selectionStart) + event.data.length > MAX_WINDOW_UNITS) {
      event.preventDefault();
      pending = undefined;
      replaceSelection(selected(), window.replacement(event.data.replace(/\r\n?/g, "\n")), undefined, event.inputType);
      return;
    }
    if (event.cancelable && !event.isComposing && !input.readOnly
      && input.selectionStart === input.selectionEnd
      && (event.inputType === "deleteContentBackward" || event.inputType === "deleteContentForward")) {
      const local = input.selectionStart;
      const seam = window.seam(local);
      const backward = event.inputType === "deleteContentBackward";
      if (seam && (backward ? local > seam.start : local < seam.end)) {
        const at = window.source(local);
        const row = snapshot.lineAt(at);
        let line = row === undefined ? undefined : snapshot.line(row);
        if (backward && row !== undefined && row > 0 && line?.start === at) line = snapshot.line(row - 1);
        const text = line && snapshot.read(line);
        if (line && text) {
          const offset = at - line.start;
          const neighbor = offset - Number(backward);
          const cluster = graphemes?.segment(text).containing(neighbor);
          const pairedEnding = text[neighbor] === "\n" && text[neighbor - 1] === "\r";
          const start = cluster?.index ?? (pairedEnding || isInsidePair(text, neighbor) ? neighbor - 1 : neighbor);
          const end = cluster ? start + cluster.segment.length : neighbor + (isInsidePair(text, neighbor + 1) ? 2 : 1);
          const range = { start: line.start + start, end: line.start + end };
          const removed = start >= 0 && end <= text.length ? snapshot.read(range) : undefined;
          if (removed) {
            event.preventDefault();
            pending = undefined;
            commitInput({ at: range.start, removed, inserted: "" }, selected(),
              { start: range.start, end: range.start, direction: "none" }, true, event.inputType);
            return;
          }
        }
      }
    }
    pending = { start: input.selectionStart, end: input.selectionEnd, direction: input.selectionDirection, kind: event.inputType };
    if (wasParked && !parked && !input.readOnly && event.cancelable
      && event.inputType === "insertText" && event.data !== null) {
      // WebKit can discard the native insertion when revealing replaces the field value.
      event.preventDefault();
      input.setRangeText(event.data, pending.start, pending.end, "end");
      update();
    }
  }

  function update(event?: Event) {
    if (composing) return;
    const prior = pending;
    pending = undefined;
    const change = event instanceof InputEvent ? event : undefined;
    const kind = change?.inputType;
    if (observeNativeMove(kind)) return;
    if (kind === "historyUndo" || kind === "historyRedo") {
      replay(kind === "historyUndo", prior?.kind === kind ? prior : undefined);
      return;
    }
    if (window.text === input.value) return;
    if (applyObservedGroupInput(kind ?? prior?.kind)) return;
    clearSelectionGroup();
    if (parked) {
      // Some insertions only report the observed input, with no cancelable beforeinput.
      if (parked.start === parked.end || !change || change.isComposing || !replaceOutsideWindow(parked, change)) {
        install(parked, true);
      }
      return;
    }
    const selectionStart = input.selectionStart;
    const selectionEnd = input.selectionEnd;
    const direction = input.selectionDirection;
    let targeted: Span | undefined = compositionSelection?.local ?? prior;
    if (!compositionSelection && prior && prior.start === prior.end && prior.kind.startsWith("delete")) {
      const removed = window.text.length - input.value.length;
      targeted = prior.kind.endsWith("Backward")
        ? { start: Math.max(0, prior.start - removed), end: prior.end }
        : { start: prior.start, end: prior.end + removed };
    }
    const edit = changedSpan(window.text, input.value, targeted);
    const source = { start: window.source(edit.old.start), end: window.source(edit.old.end) };
    const replacement = window.replacement(edit.text);
    const before = compositionSelection?.source ?? (prior
      ? sourceSelection(prior.start, prior.end, prior.direction)
      : { ...source, direction: "none" as const });
    const removed = snapshot.read(source);
    if (removed === undefined) {
      install(before, true);
      return;
    }
    if (softWrap && !removed && !replacement) {
      install(before, true);
      return;
    }

    const map = (offset: number): number => {
      if (offset <= edit.old.start) return window.source(offset);
      const end = edit.old.start + edit.text.length;
      if (offset < end) return source.start + window.replacement(edit.text.slice(0, offset - edit.old.start)).length;
      return window.source(edit.old.end + offset - end) + replacement.length - (source.end - source.start);
    };
    const selection = { start: map(selectionStart), end: map(selectionEnd), direction };
    commitInput({ at: source.start, removed, inserted: replacement }, before, selection, false,
      compositionSelection ? undefined : kind ?? prior?.kind);
  }

  function replacementRanges(changes: readonly SourceChange[], backward: boolean) {
    let delta = 0;
    return changes.map(({ at, removed, inserted }) => {
      const start = at + (backward ? delta : 0);
      delta += inserted.length - removed.length;
      const expected = backward ? inserted : removed;
      return { start, end: start + expected.length, expected, text: backward ? removed : inserted };
    });
  }

  function applyReplacements(edits: readonly SourceReplacement[], joining = false) {
    if (joining && buffer.localHistory?.replaceJoining && edits.length === 1)
      return buffer.localHistory.replaceJoining(snapshot, edits[0], edits[0].text);
    return edits.length === 1 ? buffer.replace(snapshot, edits[0], edits[0].text)
      : buffer.replaceMany?.(snapshot, edits) === true;
  }

</webhost:copy>

## Group native history without delaying peer updates

Retain a source edit for each native typing or deletion run, rather than one
Undo step per key. Join only when the next edit begins at the run's current
selection and extends the same insertion or deletion direction. Navigation,
pointer input, composition, history replay and remote revisions end the run.
Paste, table/source replacements and drag moves stay atomic actions. Preserve
the first pre-edit selection and latest post-edit selection for local replay.
The Chromium stock replay also groups Return and the first character after it
with the preceding typing command, then starts a new command. Firefox keeps
that run together, joins word deletions and permits navigation away and back to
the same caret without ending the run. WebKit keeps Return in the run, permits
Backspace within newly typed text, and selects the restored range when undoing
a deletion. Keep these observed engine boundaries explicit; the focused replay
compares both source text and selection direction instead of imposing one
engine's behavior on the others.
For Yrs, request joining history while publishing each individual source update
immediately. An older archive without that capability keeps per-input capture.
Keep lightweight before/after selection metadata beside Yrs history only while
those coordinates remain local. A peer revision retires that metadata and the
next replay translates the live selection through Yrs' returned edits instead.
It must not restore an absolute coordinate recorded before a remote insertion.

<webhost:copy id="editor-browser-history-grouping">
  function mergedHistory(edit: SourceEdit, kind?: string): SourceEdit | undefined {
    const run = historyRun;
    const prior = run?.edit;
    if (!run || !prior || prior.changes.length !== 1 || edit.changes.length !== 1
      || prior.after.start !== edit.before.start || prior.after.end !== edit.before.end
      || edit.before.start !== edit.before.end) return;
    const a = prior.changes[0], b = edit.changes[0];
    const typing = kind === "insertText" || kind === "insertLineBreak";
    const wasTyping = run.kind === "insertText" || run.kind === "insertLineBreak";
    let change: SourceChange | undefined;
    if (typing && wasTyping && !b.removed && b.at === a.at + a.inserted.length) {
      change = { ...a, inserted: a.inserted + b.inserted };
    } else if (webkitHistory && wasTyping && kind === "deleteContentBackward" && !b.inserted
      && b.at >= a.at && b.at + b.removed.length === a.at + a.inserted.length && a.inserted.endsWith(b.removed)) {
      change = { ...a, inserted: a.inserted.slice(0, a.inserted.length - b.removed.length) };
    } else if ((kind === run.kind || webkitHistory && kind?.startsWith("deleteContent")
      && run.kind.startsWith("deleteContent")) && !a.inserted && !b.inserted) {
      if ((kind === "deleteContentBackward" || geckoHistory && kind === "deleteWordBackward")
        && b.at + b.removed.length === a.at)
        change = { at: b.at, removed: b.removed + a.removed, inserted: "" };
      else if ((kind === "deleteContentForward" || geckoHistory && kind === "deleteWordForward") && b.at === a.at)
        change = { ...a, removed: a.removed + b.removed };
    }
    return change ? { changes: [change], before: prior.before, after: edit.after } : undefined;
  }

  function commit(edit: SourceEdit, revealCaret = false, kind?: string) {
    interaction++;
    verticalGoal = undefined;
    const replacements = replacementRanges(edit.changes, false);
    const provisional = visibleParagraphsAfterEdit(replacements);
    if (buffer.localHistory && !buffer.localHistory.replaceJoining) kind = undefined;
    const merged = mergedHistory(edit, kind);
    const joining = !!merged && (!!buffer.localHistory || undo.at(-1) === historyRun?.edit);
    const afterBreak = !geckoHistory && !webkitHistory && historyRun?.kind === "insertLineBreak" && kind === "insertText";
    if (input.readOnly || !applyReplacements(replacements, joining)) {
      historyRun = undefined;
      install(edit.before, true);
      return false;
    }
    const recorded = joining ? merged! : edit;
    const deleted = recorded.changes.length === 1 ? recorded.changes[0] : undefined;
    if (webkitHistory && kind?.startsWith("delete") && deleted && !deleted.inserted && deleted.removed) {
      recorded.before = { start: deleted.at, end: deleted.at + deleted.removed.length,
        direction: kind.endsWith("Backward") ? "backward" : "forward" };
    }
    // Yrs owns source history. Keep only its selections here, and retire
    // those absolute coordinates whenever a remote revision arrives.
    const entry = buffer.localHistory ? { ...recorded, changes: [] } : recorded;
    if (joining) undo[undo.length - 1] = entry;
    else undo.push(entry);
    if (undo.length > 256) undo.shift();
    redo.length = 0;
    historyRun = kind && !afterBreak ? { edit: recorded,
      kind: webkitHistory && joining && recorded.changes[0]?.inserted ? "insertText" : kind } : undefined;
    snapshot.close();
    snapshot = buffer.snapshot();
    renewWrapIndex(provisional);
    restoreSelectionGroup(edit.groupAfter);
    const target = edit.groupAfter ? normalizeCrlfSelection(edit.after) : edit.after;
    showSelection(selectionGroup?.ranges[selectionGroup.primary] ?? target, revealCaret);
    publishHistory();
    return true;
  }

</webhost:copy>

Clipboard and explicit source replacements enter the same guarded commit without
a native typing kind, so they form their own actions. Replay plain history only
when its expected source still matches. For Yrs, use fresh local selection
metadata when available; after a remote revision translate the live selection
through the replica's actual returned edits.

Inline-preview visibility depends on the current visual rows. While a visible
long row is being measured for wrapping, the readable fallback still describes
that entire authored row as visible. Do not use those provisional bounds to
decode every inline entry, including distant formulas. Defer that preview query
until the measured rows publish; source input and selection stay available.
The wrapped workspace replay exercises this ordering in all browser engines.

The minimap samples line lengths directly from the open Rust snapshot.
Translate a minimap jump into the same logical scroll position used by
the native viewport so high and wrapped documents retain their selection.

A language tool can prepare a larger source batch from settled native input.
Give it source offsets before the Rust snapshot changes. A refused plan can
restore the textarea immediately, and an accepted one has one undo entry
with its final selection. Invoke contextual replay only after the source
transaction succeeds. A zero-width range uses the same native measurement
as inline decorations to anchor a popup at the caret.

<webhost:copy id="editor-browser-transactions">
  function replaceSelection(before: Selection, inserted: string, removed?: string, kind?: string) {
    if (input.readOnly) { install(before, true); return; }
    const original = removed ?? snapshot.read(before);
    if (original === undefined) { install(before, true); return; }
    if (!original && !inserted) return;
    const end = before.start + inserted.length;
    commitInput({ at: before.start, removed: original, inserted }, before, { start: end, end, direction: "none" }, true, kind);
  }

  let sourceInput: SourceInput | undefined;
  let inputPlanner: InputPlanner | undefined;
  function setSourceInput(handler?: SourceInput) { sourceInput = handler; }
  function setInputPlanner(handler?: InputPlanner) { inputPlanner = handler; }

  function commitInput(change: SourceChange, before: Selection, after: Selection, reveal: boolean, kind?: string) {
    const plan = inputPlanner?.(change, before, after, kind);
    if (plan?.change === null) {
      historyRun = undefined;
      interaction++;
      showSelection(plan.selection, true);
      scheduleCarets();
      plan.applied?.([]);
      return;
    }
    const proposed = plan?.change ?? change, target = plan?.selection ?? after;
    const prepared = sourceInput?.(proposed, target);
    if (prepared === false) { install(before, true); return; }
    if (!prepared) {
      const changes = [proposed];
      if (commit({ changes, before, after: target }, reveal, plan?.isolate ? undefined : kind)) plan?.applied?.(changes);
      return;
    }
    const selection = { ...prepared.selection, direction: target.direction };
    if (commit({ changes: prepared.changes, before, after: selection, onReplay: prepared.onReplay }, reveal)) {
      prepared.applied();
      plan?.applied?.(prepared.changes);
    }
  }

  function replaceOutsideWindow(selection: Selection, event: InputEvent): boolean {
    const kind = event.inputType;
    if (kind.startsWith("delete")) replaceSelection(selection, "", undefined, kind);
    else if ((kind === "insertText" || kind === "insertReplacementText" || kind === "insertCompositionText"
      || kind === "insertFromComposition") && event.data !== null) {
      replaceSelection(selection, window.replacement(event.data), undefined, kind);
    } else if (kind === "insertLineBreak" || kind === "insertParagraph") {
      replaceSelection(selection, window.replacement("\n"), undefined, kind);
    } else return false;
    return true;
  }

  function copyOrCut(event: ClipboardEvent) {
    const before = selected();
    const cutting = event.type === "cut";
    if (!event.clipboardData || before.start === before.end) return;
    event.preventDefault();
    if (cutting && (input.readOnly || composing)) return;
    const text = snapshot.read(before);
    if (text === undefined) return;
    event.clipboardData.setData("text/plain", text);
    if (cutting) replaceSelection(before, "", text);
  }

  function paste(event: ClipboardEvent) {
    if (!event.clipboardData || !event.clipboardData.types.includes("text/plain")) return;
    event.preventDefault();
    if (input.readOnly || composing) return;
    const text = event.clipboardData.getData("text/plain");
    if (!text) return;
    if (selectionGroup) editSelectionGroup(text);
    else replaceSelection(selected(), text);
  }

  function replay(backward: boolean, fallback = selected()) {
    historyRun = undefined;
    pending = undefined;
    if (detached || composing || input.readOnly) { install(fallback, true); return false; }
    if (buffer.localHistory) {
      const changes = buffer.localHistory.replay(backward);
      if (!changes) { install(fallback, true); return false; }
      interaction++;
      const start = changes.reduce((at, edit) => offsetAfterEdit(at, edit, true), fallback.start);
      const end = fallback.start === fallback.end ? start
        : changes.reduce((at, edit) => offsetAfterEdit(at, edit, false), fallback.end);
      snapshot.close();
      snapshot = buffer.snapshot();
      renewWrapIndex();
      const from = backward ? undo : redo;
      const to = backward ? redo : undo;
      const metadata = from.pop();
      if (metadata) to.push(metadata);
      const selection = metadata ? backward ? metadata.before : metadata.after
        : { start: Math.min(start, end), end: Math.max(start, end), direction: fallback.direction };
      showSelection(selection, true);
      publishHistory();
      metadata?.onReplay?.(backward);
      return true;
    }
    const from = backward ? undo : redo;
    const to = backward ? redo : undo;
    const edit = from.at(-1);
    if (!edit) { install(fallback, true); return false; }
    interaction++;
    const replacements = replacementRanges(edit.changes, backward);
    if (replacements.some(range => snapshot.read(range) !== range.expected)) {
      undo.length = redo.length = 0;
      install(fallback, true);
      publishHistory();
      return false;
    }
    const provisional = visibleParagraphsAfterEdit(replacements);
    if (!applyReplacements(replacements)) {
      install(fallback, true);
      return false;
    }
    from.pop();
    to.push(edit);
    snapshot.close();
    snapshot = buffer.snapshot();
    renewWrapIndex(provisional);
    const selection = backward ? edit.before : edit.after;
    const savedGroup = backward ? edit.groupBefore : edit.groupAfter;
    restoreSelectionGroup(savedGroup);
    const target = savedGroup ? normalizeCrlfSelection(selection) : selection;
    showSelection(selectionGroup?.ranges[selectionGroup.primary] ?? target, true);
    publishHistory();
    edit.onReplay?.(backward);
    return true;
  }

  function replayCommand(backward: boolean) {
    const available = history();
    if (!(backward ? available.sourceUndo : available.sourceRedo)) return false;
    input.focus({ preventScroll: true });
    return replay(backward);
  }

  // Native snapshots can locate a line without copying the document prefix.
  function position() {
    const selection = detached?.selection ?? selected();
    return positionAt(selection.direction === "backward" ? selection.start : selection.end);
  }

  function positionAt(offset: number) {
    const row = snapshot.lineAt(offset);
    const start = row === undefined ? undefined : snapshot.line(row)?.start;
    return row === undefined || start === undefined ? undefined : { line: row, character: offset - start };
  }

  function offsetAt({ line, character }: { line: number; character: number }) {
    if (!Number.isSafeInteger(line) || line < 0 || !Number.isSafeInteger(character) || character < 0) return;
    const row = snapshot.line(line);
    if (row && character <= contentEnd(row) - row.start) return row.start + character;
  }

  function visibleRows() {
    if (detached) return [];
    const top = verticalViewport.top;
    const first = logicalAt(top);
    const last = logicalAt(top + Math.max(0, viewport.clientHeight - 1));
    const end = Math.min(snapshot.lines, (wrapRows?.paragraphs.get(last)?.last ?? last) + 1);
    const rows: { line: number; start: number; end: number; y: number }[] = [];
    for (let line = first; line < end; line++) {
      const span = snapshot.line(line);
      if (span) rows.push({ line, ...span, y: lineTop(line) - top });
    }
    return rows;
  }

  function visiblePreviewOffsets(): Span | undefined {
    if (detached || viewport.clientHeight === 0) return undefined;
    // The readable fallback is still one long row while its wrap job runs.
    // Its bounds cannot authorize decoding every offscreen inline preview.
    if (measuringLongWrapRow !== undefined && longWrapRowIsVisible(measuringLongWrapRow)) return undefined;
    const top = verticalViewport.top;
    const bottom = top + viewport.clientHeight - 1;
    const first = visualSliceAtY(Math.min(snapshot.lines - 1, logicalAt(top)), top);
    const last = visualSliceAtY(Math.min(snapshot.lines - 1, logicalAt(bottom)), bottom);
    if (!first || !last) return undefined;
    const start = Math.max(first.start, window.start);
    const end = Math.min(last.end, window.source(window.text.length));
    return start < end ? { start, end } : undefined;
  }

  function sourceY(offset: number) {
    if (detached) return undefined;
    const row = snapshot.lineAt(offset);
    const part = row === undefined ? undefined : visualSlice(row, offset);
    return part ? part.y - verticalViewport.top : undefined;
  }

  function projectionAvailable(range: Span) {
    if (detached || composing || range.start >= range.end) return false;
    const selection = selected();
    return (selection.start > range.end || selection.end < range.start)
      && !buffer.remoteCarets?.().some(caret => range.start <= caret.offset && caret.offset <= range.end);
  }

  // A block can mask only complete authored rows in the native input window.
  function blockRect(range: Span) {
    const first = snapshot.lineAt(range.start), last = snapshot.lineAt(range.end);
    if (first === undefined || last === undefined) return;
    const y = lineTop(first) - verticalViewport.top;
    if (wrapRows?.paragraphs.has(first) || wrapRows?.paragraphs.has(last)) return;
    const height = layoutTop(last + 1) - lineTop(first);
    const width = viewport.clientWidth;
    if (y < 0 || y + height > viewport.clientHeight || width <= 0) return;
    const head = snapshot.line(first), tail = snapshot.line(last);
    if (!head || !tail) return;
    const stop = contentEnd(tail);
    if (range.end > stop || !projectionAvailable({ start: head.start, end: stop })) return;
    const from = window.local(head.start), start = window.local(range.start);
    const end = window.local(range.end), to = window.local(stop);
    if (from === undefined || start === undefined || end === undefined || to === undefined) return;
    if (!/^[\t ]*$/.test(window.text.slice(from, start)) || !/^[\t ]*$/.test(window.text.slice(end, to))) return;
    return { x: 0, y, width, height };
  }

  function inlineRect(range: Span) {
    if (!projectionAvailable(range)) return;
    return sourceInlineRect(range);
  }

  function occurrenceRect(range: Span) {
    if (detached || composing || range.start >= range.end) return;
    return sourceInlineRect(range);
  }

  function caretRect(offset: number) {
    if (detached || composing) return;
    return sourceInlineRect({ start: offset, end: offset });
  }

  function lineCount() { return snapshot.lines; }

  function lineLength(index: number) {
    const line = snapshot.line(index);
    return line ? contentEnd(line) - line.start : 0;
  }

  function scrollToLine(index: number) {
    if (detached || composing || !snapshot.line(index)) return;
    const top = lineTop(index) - (viewport.clientHeight - ROW_HEIGHT) / 2;
    verticalViewport.top = Math.max(0, top);
  }

  function sourceInlineRect(range: Span) {
    const row = snapshot.lineAt(range.start);
    if (row === undefined) return;
    const line = snapshot.line(row);
    const part = visualSlice(row, range.start);
    if (!line || !part || range.end > part.end) return;
    const y = part.y - verticalViewport.top;
    if (y < 0 || y + ROW_HEIGHT > viewport.clientHeight) return;
    const from = nativePartStart(Math.max(part.start, window.start), part.continuation);
    const to = window.local(Math.min(part.end, window.source(window.text.length)), true);
    const start = window.local(range.start), end = window.local(range.end, true);
    if (from === undefined || to === undefined || start === undefined || end === undefined || start < from || end > to) return;
    if (!inlineMeasure) {
      inlineMeasure = input.ownerDocument.createElement("span");
      inlineMeasure.className = measure.className;
      overlay.append(inlineMeasure);
    }
    if (measuredInline?.window !== window || measuredInline.row !== part.y) {
      const node = input.ownerDocument.createTextNode(window.text.slice(from, to) || "\u200b");
      inlineMeasure.replaceChildren(node);
      measuredInline = { window, row: part.y, node };
    }
    const { node } = measuredInline;
    const selectedText = input.ownerDocument.createRange();
    selectedText.setStart(node, start - from);
    selectedText.setEnd(node, end - from);
    const rects = selectedText.getClientRects();
    if (rects.length !== 1) return;
    const rect = rects[0];
    const left = input.getBoundingClientRect().left - viewport.getBoundingClientRect().left
      + parseFloat(view.getComputedStyle(input).paddingLeft) - input.scrollLeft;
    const x = left + rect.left - inlineMeasure.getBoundingClientRect().left;
    if (x < 0 || (rect.width <= 0 && range.start !== range.end) || x + rect.width > viewport.clientWidth) return;
    return { x, y, width: rect.width, height: ROW_HEIGHT };
  }

  function revealLocation(row: number, character = 0, end?: {row: number; character: number}) {
    historyRun = undefined;
    if (detached || composing || !Number.isSafeInteger(row) || row < 0
      || !Number.isSafeInteger(character) || character < 0) return false;
    const line = snapshot.line(row);
    if (!line) return false;
    const offset = line.start + character;
    if (offset > contentEnd(line) || snapshot.lineAt(offset) !== row) return false;
    interaction++;
    input.focus({ preventScroll: true });
    verticalGoal = undefined;
    const endLine = end && snapshot.line(end.row);
    const head = end && endLine && end.character >= 0 && endLine.start + end.character <= contentEnd(endLine)
      ? Math.max(offset, endLine.start + end.character) : offset;
    showSelection({ start: offset, end: head, direction: head === offset ? "none" : "forward" }, true);
    return true;
  }

  function selectRange(range: SelectionTarget) {
    historyRun = undefined;
    if (detached || composing || !Number.isSafeInteger(range.start) || !Number.isSafeInteger(range.end)
      || range.start < 0 || range.end < range.start || range.end > snapshot.length
      || snapshot.lineAt(range.start) === undefined || snapshot.lineAt(range.end) === undefined) return false;
    clearSelectionGroup();
    interaction++;
    verticalGoal = undefined;
    const direction = range.direction ?? "forward";
    showSelection({ ...range, direction }, true);
    buffer.publishCaret?.(snapshot, direction === "backward" ? range.start : range.end);
    return true;
  }

  function canSelectGroup() {
    return !detached && !composing && !input.readOnly && !buffer.localHistory && !!buffer.replaceMany;
  }

  function sameGroupPrimary(group: SelectionGroup, selection: Selection) {
    const primary = group.ranges[group.primary];
    return primary.start === selection.start && primary.end === selection.end &&
      (primary.start === primary.end || (primary.direction === "backward") === (selection.direction === "backward"));
  }

  function activeSelectionGroup() {
    if (selectionGroup && (!canSelectGroup() || !sameGroupPrimary(selectionGroup, selected()))) clearSelectionGroup();
    return selectionGroup;
  }

  function groupSelectionChanged() {
    // A projected selection can emit events while the textarea is still
    // installing its value. Observe the settled selection on the next frame.
    if (selectionGroup) scheduleCarets();
  }

  function clearSelectionGroup() {
    if (!selectionGroup) return;
    selectionGroup = undefined;
    groupMarks.replaceChildren();
  }

  function showSelectionGroup(group: SelectionGroup) {
    clearSelectionGroup();
    selectionGroup = group.ranges.length > 1 ? group : undefined;
    interaction++;
    historyRun = undefined;
    verticalGoal = undefined;
    showSelection(group.ranges[group.primary], true);
  }

  function splitsCrlf(at: number) {
    return at > 0 && at < snapshot.length && snapshot.read({ start: at - 1, end: at + 1 }) === "\r\n";
  }

  function normalizeCrlfSelection(selection: Selection) {
    const { start, end } = selection;
    return { ...selection, start: start + Number(splitsCrlf(start)), end: end + Number(splitsCrlf(end)) };
  }

  function restoreSelectionGroup(group: SelectionGroup | undefined) {
    clearSelectionGroup();
    if (!group || !canSelectGroup()) return;
    const ranges: Selection[] = [];
    let primary = 0;
    for (const [index, original] of group.ranges.entries()) {
      const range = normalizeCrlfSelection(original);
      const previous = ranges.at(-1);
      if (!previous || previous.start !== range.start || previous.end !== range.end) ranges.push(range);
      if (index === group.primary) primary = ranges.length - 1;
    }
    if (ranges.length > 1) selectionGroup = { ...group, ranges, primary };
  }

  function selectMatches(matches: readonly Span[]) {
    if (!canSelectGroup() || !matches.length || matches.length > SOURCE_SELECTION_LIMIT) return false;
    const ranges: Selection[] = [];
    const selection = selected();
    const origin = selection.direction === "backward" ? selection.start : selection.end;
    let primary = -1, previous: Span | undefined;
    for (const { start, end } of matches) {
      if (!Number.isSafeInteger(start) || !Number.isSafeInteger(end) || start < 0 || end < start ||
        (previous && (start < previous.end || start === previous.start)) || splitsCrlf(start) || splitsCrlf(end) ||
        snapshot.lineAt(start) === undefined || snapshot.lineAt(end) === undefined) return false;
      if (primary < 0 && (end > origin || start === origin)) primary = ranges.length;
      previous = { start, end };
      ranges.push({ start, end, direction: start === end ? "none" : "forward" });
    }
    showSelectionGroup({ ranges, primary: Math.max(0, primary) });
    return true;
  }

  function clampedColumn(line: number, column: number) {
    const row = snapshot.line(line);
    if (!row) return;
    const point = Math.min(row.start + column, contentEnd(row));
    if (snapshot.lineAt(point) !== undefined) return point;
    if (point > row.start) return point - 1;
  }

  function selectRectangle() {
    if (!canSelectGroup()) return false;
    const selection = selected();
    const first = positionAt(selection.start), last = positionAt(selection.end);
    if (!first || !last || last.line <= first.line || last.line - first.line >= SOURCE_SELECTION_LIMIT) return false;
    const left = Math.min(first.character, last.character), right = Math.max(first.character, last.character);
    const ranges: Selection[] = [];
    for (let line = first.line; line <= last.line; line++) {
      const start = clampedColumn(line, left), end = clampedColumn(line, right);
      if (start === undefined || end === undefined) return false;
      ranges.push({ start, end, direction: start === end ? "none" : selection.direction === "backward" ? "backward" : "forward" });
    }
    showSelectionGroup({ ranges, primary: selection.direction === "backward" ? 0 : ranges.length - 1 });
    return true;
  }

  function addCursor(direction: -1 | 1) {
    if (!canSelectGroup()) return false;
    const active = activeSelectionGroup();
    const ranges = active?.ranges ?? [selected()];
    if (ranges.length >= SOURCE_SELECTION_LIMIT) return false;
    const outer = direction < 0 ? ranges[0] : ranges[ranges.length - 1];
    const head = positionAt(outer.direction === "backward" ? outer.start : outer.end);
    const line = snapshot.lineAt(direction < 0 ? outer.start : outer.end);
    if (!head || line === undefined || line + direction < 0 || line + direction >= snapshot.lines) return false;
    const goalColumn = active?.goalColumn ?? head.character;
    const at = clampedColumn(line + direction, goalColumn);
    if (at === undefined) return false;
    const added = { start: at, end: at, direction: "none" as const };
    showSelectionGroup(direction < 0 ? { ranges: [added, ...ranges], primary: 0, goalColumn }
      : { ranges: [...ranges, added], primary: ranges.length, goalColumn });
    return true;
  }

  function adjacentGrapheme(at: number, direction: -1 | 1): Span | undefined {
    if (direction < 0 ? at === 0 : at === snapshot.length) return { start: at, end: at };
    const row = snapshot.lineAt(at);
    let line = row === undefined ? undefined : snapshot.line(row);
    if (direction < 0 && row !== undefined && row > 0 && line?.start === at) line = snapshot.line(row - 1);
    if (!line || line.end - line.start > MAX_WINDOW_UNITS) return;
    const text = snapshot.read(line);
    if (!text) return;
    const neighbor = at - line.start - Number(direction < 0);
    const cluster = graphemes?.segment(text).containing(neighbor);
    if (cluster) return { start: line.start + cluster.index, end: line.start + cluster.index + cluster.segment.length };
    const paired = text[neighbor] === "\n" && text[neighbor - 1] === "\r";
    const start = neighbor - Number(paired || isInsidePair(text, neighbor));
    const end = start + (text.slice(start, start + 2) === "\r\n" || isInsidePair(text, start + 1) ? 2 : 1);
    if (start >= 0 && end <= text.length) return { start: line.start + start, end: line.start + end };
  }

  // Some browsers report committed text only through input. Require the
  // observed change to target the old primary range before replaying it.
  function applyObservedGroupInput(kind?: string) {
    if (!selectionGroup || !canSelectGroup() || compositionSelection) return false;
    const primary = selectionGroup.ranges[selectionGroup.primary];
    const typing = kind === "insertText" || kind === "insertLineBreak" || kind === "insertParagraph";
    const direction = kind === "deleteContentBackward" ? -1 : kind === "deleteContentForward" ? 1 : undefined;
    if (!typing && !direction) return false;
    const source = direction && primary.start === primary.end ? adjacentGrapheme(primary.start, direction) : primary;
    if (!source) return false;
    const start = window.local(source.start), end = window.local(source.end, start !== undefined && source.start !== source.end);
    if (start === undefined || end === undefined) return false;
    const edit = changedSpan(window.text, input.value, { start, end });
    if (edit.old.start !== start || edit.old.end !== end || (direction && edit.text)) return false;
    install(primary, true);
    editSelectionGroup(edit.text, direction);
    return true;
  }

  function editSelectionGroup(text: string, direction?: -1 | 1) {
    const group = activeSelectionGroup();
    if (!group) return false;
    const changes: SourceChange[] = [];
    const ranges: Selection[] = [];
    let shift = 0, through = 0, primary = 0;
    for (const [index, selectedRange] of group.ranges.entries()) {
      const range = direction && selectedRange.start === selectedRange.end
        ? adjacentGrapheme(selectedRange.start, direction) : selectedRange;
      if (!range || range.start < through) return false;
      through = range.end;
      const removed = snapshot.read(range);
      if (removed === undefined) return false;
      let inserted = text;
      if (text.includes("\n")) {
        const row = snapshot.lineAt(range.start), line = row === undefined ? undefined : snapshot.line(row);
        const eol = line && line.end - contentEnd(line) === 2 ? "\r\n" : "\n";
        inserted = text.replace(/\r?\n/g, eol);
      }
      if (removed !== inserted) changes.push({ at: range.start, removed, inserted });
      const at = range.start + inserted.length + shift;
      shift += inserted.length - removed.length;
      if (ranges.at(-1)?.end !== at) ranges.push({ start: at, end: at, direction: "none" });
      if (index === group.primary) primary = ranges.length - 1;
    }
    const after = { ranges, primary };
    if (!changes.length) { showSelectionGroup(after); return true; }
    return commit({ changes, before: group.ranges[group.primary], after: ranges[primary],
      groupBefore: group, groupAfter: after }, true);
  }

  function replaceMatch(range: Span, expected: string, replacement: string, reveal = true) {
    if (detached || composing || input.readOnly || snapshot.read(range) !== expected) return false;
    if (expected === replacement) return true;
    const end = range.start + replacement.length;
    return commit({ changes: [{ at: range.start, removed: expected, inserted: replacement }], before: selected(),
      after: { start: end, end, direction: "none" } }, reveal);
  }

  function replaceMatches(changes: readonly SourceChange[], selection?: SelectionTarget, onReplay?: SourceEdit["onReplay"]) {
    if (detached || composing || input.readOnly || !changes.length) return false;
    if (changes.some(({ at, removed }) => snapshot.read({ start: at, end: at + removed.length }) !== removed)) return false;
    const before = selected();
    if (selection) {
      const length = changes.reduce((size, edit) => size + edit.inserted.length - edit.removed.length, snapshot.length);
      if (![selection.start, selection.end].every(offset => Number.isSafeInteger(offset) && offset >= 0 && offset <= length)
        || selection.start > selection.end) return false;
      return commit({ changes, before, after: { ...selection, direction: selection.start === selection.end ? "none" : selection.direction ?? "forward" }, onReplay });
    }
    function translate(offset: number) {
      let delta = 0;
      for (const { at, removed, inserted } of changes) {
        if (offset <= at) break;
        if (offset < at + removed.length) return at + delta + inserted.length;
        delta += inserted.length - removed.length;
      }
      return offset + delta;
    }
    const after = { start: translate(before.start), end: translate(before.end), direction: before.direction };
    return commit({ changes, before, after });
  }

  function showSelection(selection: Selection, revealCaret: boolean) {
    if (revealCaret) {
      const caret = selection.direction === "backward" ? selection.start : selection.end;
      const line = snapshot.lineAt(caret);
      const y = line === undefined ? undefined : visualSlice(line, caret, selection.upstream)?.y;
      if (y !== undefined && (y < verticalViewport.top || y + ROW_HEIGHT > verticalViewport.top + viewport.clientHeight)) {
        wrapAnchor = undefined;
        updateScrollHeight();
        verticalViewport.top = y;
      }
    }
    install(selection, true, revealCaret);
  }

  const releaseRemote = buffer.observeRemote?.((track) => {
    const selection = detached?.selection ?? selected();
    const populated = snapshot.length !== 0;
    const start = populated ? track(selection.start) : undefined;
    const end = selection.start === selection.end ? start : track(selection.end, false);
    const top = detached?.top ?? verticalViewport.top;
    const lineOffset = snapshot.line(detached?.logicalTop ?? logicalAt(top))?.start;
    const origin = !populated || lineOffset === undefined ? undefined : track(lineOffset);
    return () => {
      // These transactions use absolute source offsets from the old revision.
      undo.length = redo.length = 0;
      historyRun = undefined;
      verticalGoal = undefined;
      clearSelectionGroup();
      cancelDrag();
      snapshot.close();
      snapshot = buffer.snapshot();
      renewWrapIndex();
      const line = origin?.();
      const row = line === undefined ? undefined : snapshot.lineAt(line);
      const a = start?.() ?? Math.min(selection.start, snapshot.length);
      const b = end?.() ?? Math.min(selection.end, snapshot.length);
      const mapped = { ...selection, start: Math.min(a, b), end: Math.max(a, b) };
      const mappedTop = row === undefined ? top : lineTop(row) + top % ROW_HEIGHT;
      if (detached) {
        // Detached browser nodes have no scroll geometry. Keep translating
        // authored anchors in the retained state and restore them on attach.
        detached.selection = mapped;
        detached.top = mappedTop;
        detached.logicalTop = row;
        return;
      }
      // Update spacer height before restoring the viewport anchor.
      updateScrollHeight();
      if (row !== undefined) verticalViewport.top = mappedTop;
      if (row !== undefined && wrapRows) wrapAnchor = { row, inset: top % ROW_HEIGHT };
      install(mapped, true);
      publishHistory();
    };
  });
  const compositionStart = () => {
    if (composing) return;
    clearSelectionGroup();
    historyRun = undefined;
    // Subsequent beforeinput events address the marked draft. Retain the
    // original window range so the final diff cannot reinterpret a folded CRLF.
    compositionSelection = { source: selected(), local: parked ? undefined : {
      start: input.selectionStart, end: input.selectionEnd,
    } };
    pending = undefined;
    composing = true;
    interaction++;
    buffer.deferRemote?.(true);
    publishHistory();
  };
  const compositionEnd = (event: CompositionEvent) => {
    composing = false;
    if (compositionSelection && event.data === "") {
      // A canceled native preedit can delete its provisional selection. The
      // source was private throughout; restore it without creating history.
      pending = undefined;
      install(compositionSelection.source, true);
    } else if (parked && parked.start !== parked.end && event.data && input.value !== window.text) {
      pending = undefined;
      replaceSelection(parked, window.replacement(event.data));
    } else {
      update();
    }
    compositionSelection = undefined;
    buffer.deferRemote?.(false);
    setSoftWrap(requestedSoftWrap);
    setProseParagraphs(requestedParagraphs);
    applyCodeWindow();
    if (fontProbe.getBoundingClientRect().width !== fontProbeWidth) resize();
    scheduleCarets();
    publishHistory();
  };
  const observer = new ResizeObserver(resize);
  observer.observe(viewport);
  observer.observe(fontProbe);
  viewport.addEventListener("scroll", scroll);
  viewport.addEventListener("wheel", wheel, { passive: false });
  input.addEventListener("scroll", nativeHorizontalScroll);
  input.addEventListener("pointerdown", pointer);
  view.addEventListener("pointermove", dragMove, true);
  view.addEventListener("mousemove", suppressNativeDrag, true);
  view.addEventListener("pointerup", dragStop, true);
  view.addEventListener("pointercancel", dragStop, true);
  view.addEventListener("blur", cancelDrag);
  input.addEventListener("keydown", key);
  input.addEventListener("selectionchange", groupSelectionChanged);
  input.addEventListener("select", groupSelectionChanged);
  input.addEventListener("beforeinput", beforeInput);
  input.addEventListener("input", update);
  input.addEventListener("dragstart", beginNativeMove);
  input.addEventListener("drop", landNativeMove);
  input.addEventListener("dragend", endNativeMove);
  input.addEventListener("copy", copyOrCut);
  input.addEventListener("cut", copyOrCut);
  input.addEventListener("paste", paste);
  input.addEventListener("compositionstart", compositionStart);
  input.addEventListener("compositionend", compositionEnd);
  if (presence || buffer.publishCaret) {
    input.addEventListener("focus", activateCaret);
    input.addEventListener("select", scheduleCarets);
    input.addEventListener("selectionchange", scheduleCarets);
    input.addEventListener("keyup", scheduleCarets);
    input.addEventListener("pointerup", scheduleCarets);
    input.addEventListener("scroll", scheduleCarets);
  }
  const initial = buffer.initialCaret?.();
  if (detached) resume();
  else if (initial !== undefined && snapshot.lineAt(initial) !== undefined) {
    showSelection({ start: initial, end: initial, direction: "none" }, true);
  } else resize();
  function captureNavigationViewport(): SourceViewport | undefined {
    if (composing || detached) return;
    return { selection: selected(), top: verticalViewport.top, left: viewport.scrollLeft, inputLeft: input.scrollLeft,
      logicalTop: softWrap ? logicalAt(verticalViewport.top) : undefined };
  }

  function suspend() {
    historyRun = undefined;
    if (detached) return true;
    const saved = captureNavigationViewport();
    // Uncommitted IME input cannot be carried into a different tab focus.
    if (!saved) return false;
    detached = saved;
    clearSelectionGroup();
    pending = undefined;
    cancelLongWrap();
    releaseCodeContext();
    hasCaret = false;
    buffer.publishCaret?.(snapshot, undefined);
    cancelDrag();
    if (caretFrame !== undefined) { cancelAnimationFrame(caretFrame); caretFrame = undefined; }
    return true;
  }
  function resume() {
    const saved = detached;
    if (!saved) return;
    detached = undefined;
    installViewport(saved);
    publishHistory();
  }

  // Navigation restores the same coordinates as remounting a retained tab.
  // This changes the native view only, leaving draft bytes and undo entries in place.
  function restoreNavigationViewport(saved: SourceViewport) {
    if (detached || composing || snapshot.lineAt(saved.selection.start) === undefined ||
      snapshot.lineAt(saved.selection.end) === undefined) return false;
    historyRun = undefined;
    verticalGoal = undefined;
    wrapAnchor = undefined;
    interaction++;
    input.focus({ preventScroll: true });
    installViewport(saved);
    scheduleCarets();
    return true;
  }

  function installViewport(saved: SourceViewport) {
    updateScrollHeight();
    verticalViewport.top = saved.top;
    viewport.scrollLeft = saved.left;
    install(saved.selection, true);
    // Recreated panes need a measured spacer before the browser can pan.
    if (horizontal && viewport.scrollLeft !== saved.left) {
      viewport.scrollLeft = saved.left;
      install(saved.selection, true);
    } else if (!horizontal) input.scrollLeft = saved.inputLeft;
  }
  function dispose() {
    cancelDrag();
    cancelLongWrap();
    releaseCodeContext();
    overlay.remove();
    observer.disconnect();
    viewport.removeEventListener("scroll", scroll);
    viewport.removeEventListener("wheel", wheel);
    input.removeEventListener("scroll", nativeHorizontalScroll);
    input.removeEventListener("pointerdown", pointer);
    view.removeEventListener("pointermove", dragMove, true);
    view.removeEventListener("mousemove", suppressNativeDrag, true);
    view.removeEventListener("pointerup", dragStop, true);
    view.removeEventListener("pointercancel", dragStop, true);
    view.removeEventListener("blur", cancelDrag);
    input.removeEventListener("keydown", key);
    input.removeEventListener("selectionchange", groupSelectionChanged);
    input.removeEventListener("select", groupSelectionChanged);
    input.removeEventListener("beforeinput", beforeInput);
    input.removeEventListener("input", update);
    input.removeEventListener("dragstart", beginNativeMove);
    input.removeEventListener("drop", landNativeMove);
    input.removeEventListener("dragend", endNativeMove);
    input.removeEventListener("copy", copyOrCut);
    input.removeEventListener("cut", copyOrCut);
    input.removeEventListener("paste", paste);
    input.removeEventListener("compositionstart", compositionStart);
    input.removeEventListener("compositionend", compositionEnd);
    if (presence || buffer.publishCaret) {
      input.removeEventListener("focus", activateCaret);
      input.removeEventListener("select", scheduleCarets);
      input.removeEventListener("selectionchange", scheduleCarets);
      input.removeEventListener("keyup", scheduleCarets);
      input.removeEventListener("pointerup", scheduleCarets);
      input.removeEventListener("scroll", scheduleCarets);
      if (caretFrame !== undefined) cancelAnimationFrame(caretFrame);
      releaseCarets?.();
      buffer.publishCaret?.(snapshot, undefined);
    }
    releaseRemote?.();
    buffer.deferRemote?.(false);
    snapshot.close();
  }
  return {
    suspend, resume, dispose, history, publishHistory, replayCommand, position, positionAt, sourceOffsetAtPoint, offsetAt, isComposing: () => composing,
    revealLocation, captureNavigationViewport, restoreNavigationViewport, visibleRows, visiblePreviewOffsets, sourceY, inlineRect, occurrenceRect, caretRect, blockRect,
    lineCount, lineLength, scrollToLine,
    setSoftWrap, setProseParagraphs,
    get softWrap() { return softWrap; },
    selection: selected, selectRange, selectMatches, selectRectangle, addCursor,
    groupActive: () => !!selectionGroup && canSelectGroup(), clearSelectionGroup, replaceMatch, replaceMatches, setSourceInput, setInputPlanner,
    get interaction() { return interaction; },
    session: () => detached && { viewport: detached, undo, redo },
  };
}
</webhost:copy>

The textarea and the hidden measuring spans share `--rust-editor-font-size`.
The browser still uses an 18-pixel row pitch. A fixed string in a hidden span
lets the resize observer notice a glyph-width change even when the viewport
stays the same size. Rebuild the source-relative wrap index and its deferred
measurements from the current view anchor when either dimension changes.
The viewport owns scroll restoration. Disable browser scroll anchoring inside
it so a moving textarea or a font change cannot also adjust the scroll offset.

<webhost:copy id="editor-browser-style">
.rust-editor {
  block-size: 100%;
  overflow: auto;
  overflow-anchor: none;
  background: Field;
}

.rust-editor-spacer {
  position: relative;
}

.rust-editor-field {
  box-sizing: border-box;
  display: block;
  width: 100%;
  height: 100%;
  padding: 0 2px;
  margin: 0;
  border: 0;
  outline: 0;
  resize: none;
  background: Field;
  color: FieldText;
  font: var(--rust-editor-font-size, 14px)/18px monospace;
  white-space: pre;
}

.rust-editor .rust-editor-field {
  position: absolute;
  inset-inline-start: 0;
  overflow-y: hidden;
}

.rust-editor .rust-editor-field--horizontal {
  overflow-x: hidden;
}

.rust-editor-presence {
  position: absolute;
  inset: 0;
  overflow: hidden;
  pointer-events: none;
}

.rust-editor-caret-measure {
  position: absolute;
  visibility: hidden;
  font: var(--rust-editor-font-size, 14px)/18px monospace;
  white-space: pre;
}

.rust-editor-peer-caret {
  position: absolute;
  inset-block-start: 0;
  inset-inline-start: 0;
  width: 2px;
  height: 18px;
}

.rust-editor-secondary-selection {
  position: absolute;
  inset-block-start: 0;
  inset-inline-start: 0;
  height: 18px;
  background: Highlight;
  opacity: 0.35;
}

.rust-editor-secondary-selection[data-kind="caret"] {
  background: FieldText;
  opacity: 1;
}
</webhost:copy>

## Compare against a standalone browser textarea

The small fixture page mounts either surface and does not load document data
until the driver supplies it.

<webhost:copy id="editor-browser-fixture-page">
<!doctype html>
<html lang="en">
  <head>
    <meta charset="UTF-8">
    <title>Browser editor comparison</title>
  </head>
  <body style="margin:0">
    <main id="fixture" style="width:560px;height:216px"></main>
    <script type="module" src="./fixture.tsx"></script>
  </body>
</html>
</webhost:copy>

Use the same source bytes for the two editors. Expose full document reads for
the small trace and the final source row for the large check. The benchmark mode
separates source fetch, WASM fetch/instantiation and buffer construction. Its open
measurement continues through mounting and two animation frames; fixture module
loading precedes these clocks. Normal editing modes retain the same buffer path.

<webhost:copy id="editor-browser-fixture-modes">
import { createRoot } from "react-dom/client";
import { flushSync } from "react-dom";
import { RustEditor } from "./Editor";
import { connectEditorRoom, loadEditor, loadPackagedEditorReplica, loadPackagedEditorRoom, openReplica } from "./buffer";
import type { EditorReplica, EditorSnapshot } from "./buffer";

const root = document.querySelector<HTMLElement>("#fixture")!;
const params = new URLSearchParams(location.search);
const mode = params.get("mode");
const usesPreview = mode === "room" && params.has("savedPreview");
const sourceReadStarted = performance.now();
const source = mode === "yjs" || mode === "room" && !usesPreview ? undefined
  : new Uint8Array(await (await fetch("/fixture-source")).arrayBuffer());
const sourceReadMs = performance.now() - sourceReadStarted;
let benchmark: unknown;
let read: (full: boolean) => string | undefined;
let clientID: number | undefined;
let peerCaret: (() => number | undefined) | undefined;
let peerEdit: ((start: number, end: number, text: string) => boolean) | undefined;
let peerSource: (() => string | undefined) | undefined;
let peerUpdates = 0;
let shape: ((...args: Parameters<EditorSnapshot["wrap"]>) => ReturnType<EditorSnapshot["wrap"]>) | undefined;

function roomEndpoint() {
  const endpoint = new URL("/api/ws", params.get("engine") ?? location.href);
  endpoint.protocol = endpoint.protocol === "https:" ? "wss:" : "ws:";
  endpoint.searchParams.set("doc", `doc:${params.get("room")}`);
  return endpoint;
}

if (mode === "native") {
  const native = document.createElement("textarea");
  native.className = "rust-editor-field";
  native.setAttribute("aria-label", "Source editor");
  native.wrap = "off";
  native.spellcheck = false;
  native.readOnly = params.has("readonly");
  native.value = new TextDecoder().decode(source!);
  root.append(native);
  read = () => native.value;
} else if (mode === "yjs") {
  const [{ EditorView }, { Doc }, { Awareness }, { yCollab }, { WsRealtime }] = await Promise.all([
    import("@codemirror/view"), import("yjs"), import("y-protocols/awareness"), import("y-codemirror.next"),
    import("../../src/api/realtime"),
  ]);
  const doc = new Doc();
  const text = doc.getText("source");
  const awareness = new Awareness(doc);
  const endpoint = roomEndpoint();
  const transport = new WsRealtime(endpoint.searchParams.get("doc")!, () => new WebSocket(endpoint));
  transport.bindDoc(doc, awareness);
  await transport.whenSynced();
  const view = new EditorView({
    parent: root, doc: text.toString(),
    extensions: [yCollab(text, awareness), EditorView.contentAttributes.of({ "aria-label": "Source editor" })],
  });
  read = () => text.toString();
  peerCaret = () => {
    const marker = root.querySelector(".cm-ySelectionCaret");
    return marker ? view.posAtDOM(marker) : undefined;
  };
  root.dataset.room = "synced";
  addEventListener("pagehide", () => {
    view.destroy();
    awareness.setLocalState(null);
    transport.close();
    doc.destroy();
  }, { once: true });
} else {
  const bindingsPath = "/fixture-room.js";
  const packaged = params.get("roomAssets");
  const isolatedRoom = mode === "replica-wrap-code" || mode === "replica-history"
    ? await loadPackagedEditorRoom(location.href) : undefined;
  const replica = isolatedRoom ? isolatedRoom.openReplica() : mode !== "room" ? undefined
    : packaged ? await loadPackagedEditorReplica(packaged, source)
    : openReplica(await (await import(/* @vite-ignore */ bindingsPath)).default(), source);
  let peer: EditorReplica | undefined;
  if (isolatedRoom && replica) {
    const other = isolatedRoom.openReplica();
    peer = other;
    other.onUpdate = update => { if (!replica.apply(update)) throw new Error("Room rejected the peer edit."); };
    replica.onUpdate = update => {
      peerUpdates++;
      if (!other.apply(update)) throw new Error("Peer rejected the room edit.");
    };
    peerSource = () => {
      const view = other.snapshot();
      try { return view.read({ start: 0, end: view.length }); }
      finally { view.close(); }
    };
    peerEdit = (start, end, text) => {
      const base = other.snapshot();
      try { return other.replace(base, { start, end }, text); }
      finally { base.close(); }
    };
    if (!peerEdit(0, 0, new TextDecoder().decode(source!))) throw new Error("Could not seed the replica fixture.");
  }
  const runtimeStarted = performance.now();
  const opener = replica ? undefined : await loadEditor(await (await fetch("/fixture-editor.wasm")).arrayBuffer());
  const runtimeMs = performance.now() - runtimeStarted;
  const openStarted = performance.now();
  const buffer = replica ?? opener!(source!);
  const bufferOpenMs = performance.now() - openStarted;
  const app = createRoot(root);
  let closeRoom: (() => void) | undefined;
  const softWrap = mode === "wrap-prose" || mode === "wrap-paragraph" ? "prose"
    : mode === "wrap-code" || mode === "replica-wrap-code" ? "code" : undefined;
  if (softWrap || mode === "benchmark") root.style.width = "100vw";
  const paragraph = mode === "wrap-paragraph" && source
    ? new TextDecoder().decode(source).split("\r\n\r\n", 1)[0] : undefined;
  flushSync(() => app.render(<RustEditor buffer={buffer} readOnly={mode === "room" || params.has("readonly")} softWrap={softWrap}
    proseParagraphs={paragraph ? [{ start: 0, end: paragraph.length }] : undefined} />));
  if (replica && !isolatedRoom) {
    clientID = replica.clientID;
    let admitted = false;
    closeRoom = connectEditorRoom(replica, roomEndpoint(), (state) => {
      if (state === "synced") admitted = replica.promoteSavedPreview();
      root.dataset.room = state === "synced" && !admitted ? "preview-conflict" : state;
      app.render(<RustEditor buffer={buffer} readOnly={!admitted || state === "error"} />);
    });
  }
  read = (full) => {
    const view = buffer.snapshot();
    try {
      return view.read(full ? { start: 0, end: view.length } : view.line(view.lines - 1)!);
    } finally {
      view.close();
    }
  };
  shape = (...args) => {
    const view = buffer.snapshot();
    try { return view.wrap(...args); }
    finally { view.close(); }
  };
  if (mode === "benchmark") {
    await new Promise<void>(resolve => requestAnimationFrame(() => requestAnimationFrame(() => resolve())));
    benchmark = { sourceReadMs, runtimeMs, bufferOpenMs, openFrameMs: performance.now() - openStarted };
  }
  addEventListener("pagehide", () => {
    closeRoom?.();
    app.unmount();
    buffer.close();
    peer?.close();
  }, { once: true });
}

Object.assign(window, { editorFixture: { read, benchmark, clientID, peerCaret, peerEdit, peerSource, peerUpdateCount: () => peerUpdates, shape } });
root.dataset.ready = "true";
</webhost:copy>

Drive Chromium through Playwright. Compare text and selection for typing,
navigation, deletion and Return. Exercise UTF-16 edits on a CRLF file. Then
scroll to the end of the repeated Blazor README and verify that clicking and
typing edits the correct source line while keeping the native field bounded.
Scroll away from a focused caret, then resume typing to check its retained
source position.
Start composition at a folded CRLF and replace the first candidate with
spaces. The native selection at composition start disambiguates those spaces
from the displayed line ending. Chromium drives native composition through
the browser protocol. Firefox and WebKit replay the textarea events. Check
the authored newline on commit and restore the original position with Undo.
Undo and redo from a different viewport, then verify exact bytes and the
restored selection. A remote merge must retire obsolete history, and a local
undo after the merge must reach the peer through the normal room transport.
Use a private clipboard event payload to exercise exact full-document copy,
cut and paste without changing the desktop clipboard.
Extend a selection over multiple textarea windows and reverse past its anchor.
The copied bytes distinguish a source range from merely highlighting the
currently loaded window. Hold a mouse drag past each edge of the viewport to
observe autoscroll in both directions and confirm the exact reversed range.
Run the wrapped pointer witness with HICKORY_RUST_WRAPPED_POINTER_ONLY=1.
Click either side of the first wrap in prose and in code with a synthetic
continuation indent. Resize only the height, then insert and undo at both
locations. Both must edit the same source offset and recover the clicked
visual row.
Compare double-click and drag selection against a stock textarea using the
same projected rows. Read the copied source to check the wrap seam. Delete
the dragged range and use Undo to restore the exact source and selection.
Pan into the middle of an oversized line, copy the selection retained from the
start, then click and edit the exposed source. Exercise both ends and the next
row. The textarea must stay bounded even when the line exceeds its budget.

The room replay can also launch a mounted SwiftUI peer. In that mode both
editors connect directly to the same server. A visible native caret signals
that the browser can begin editing, and the native key event and browser reply
verify both directions before we compare the captured source bytes.

Run the drop witness with `HICKORY_RUST_DROP_ONLY=1` and Firefox. Move a
selection across an authored line, compare the native textarea's destination
and selection, and read Rust source during both input events. The source must
contain the selection until the insertion arrives. Undo and Redo each restore a
complete version, including the moved CRLF and emoji.

Use `HICKORY_RUST_KEY_UNDO_ONLY=1` to compare real key sequences against the
engine's stock textarea history. Retain text and directed selections through
Undo and Redo, including typing, deletion, replacement and navigation that
returns the caret to its original position. This checks the host's grouping
policy rather than merely proving that one input event can be undone.
Serve the fixture through a Node HTTP server bound to port zero, with Vite as
middleware. Vite's standalone listener treats zero as its default port; the
Node listener actually requests an ephemeral port, so independent focused
replays do not collide. An explicitly supplied room UI port remains authoritative.
Give each replay a separate Vite dependency cache and remove it on close so a
parallel fixture cannot invalidate the modules another browser is comparing.

The prose composition replay also models native cancellation after a selected
range has already disappeared from the draft textarea. Require unchanged CRLF
source, the restored backward selection and the old redo branch. A nonempty
whitespace composition remains a real commit. These focused replays run in all
three engines; real service-IME evidence is recorded separately rather than
attributed to synthetic events.

<webhost:copy id="editor-browser-fixture-replay">
import assert from "node:assert/strict";
import { execFile, spawn } from "node:child_process";
import { once } from "node:events";
import { mkdir, readFile, writeFile, rm } from "node:fs/promises";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { promisify } from "node:util";
import { createServer as createHttpServer } from "node:http";
import { createHash } from "node:crypto";
import { chromium, firefox, webkit } from "playwright";
import { createServer } from "vite";

const [, , archive, output, engine = "chromium"] = process.argv;
const browserType = new Map([["chromium", chromium], ["firefox", firefox], ["webkit", webkit]]).get(engine);
assert(archive && output && browserType, "Usage: node verify.mjs EDITOR_WASM NEW_OUTPUT_DIRECTORY [chromium|firefox|webkit]");
function binaryFlag(name) {
  const raw = process.env[name];
  assert(raw === undefined || raw === "" || raw === "0" || raw === "1", `${name} must be 0 or 1.`);
  return raw === "1";
}
const uiPort = process.env.HICKORY_RUST_ROOM_UI_PORT ?? "0";
assert(/^(0|[1-9][0-9]*)$/.test(uiPort) && Number(uiPort) <= 65535,
  "HICKORY_RUST_ROOM_UI_PORT must be an integer from 0 through 65535.");
const replayConfig = Object.freeze({
  systemClipboard: binaryFlag("HICKORY_RUST_SYSTEM_CLIPBOARD_ONLY"),
  verticalRange: binaryFlag("HICKORY_RUST_VERTICAL_RANGE_ONLY"),
  benchmark: binaryFlag("HICKORY_RUST_BENCHMARK_ONLY"),
  accessibility: binaryFlag("HICKORY_RUST_ACCESSIBILITY_ONLY"),
  keyUndo: binaryFlag("HICKORY_RUST_KEY_UNDO_ONLY"),
  roomHistory: binaryFlag("HICKORY_RUST_ROOM_HISTORY_ONLY"),
  roomCodeContext: binaryFlag("HICKORY_RUST_ROOM_CODE_CONTEXT_ONLY"),
  uiPort: Number(uiPort),
});
await mkdir(output);
const wasm = await readFile(archive);
const project = new URL("../../../../examples/projects/blazor-todos/README.md", import.meta.url);
const demo = await readFile(project, "utf8");
const roomCodeContextOnly = replayConfig.roomCodeContext;
const roomHistoryOnly = replayConfig.roomHistory;
const packagedFixture = roomCodeContextOnly || roomHistoryOnly;
const roomCodeAssets = new Map();
if (packagedFixture) {
  const bindings = process.env.HICKORY_RUST_ROOM_BINDINGS;
  const binary = process.env.HICKORY_RUST_ROOM_WASM;
  assert(bindings && binary, "Supply the packaged room's generated bindings and Wasm.");
  roomCodeAssets.set("/hick_editor_room.json", ["application/json",
    JSON.stringify({ version: 1, module: "hick_editor_room/hick_editor.js" })]);
  roomCodeAssets.set("/hick_editor_room/hick_editor.js", ["text/javascript", await readFile(bindings)]);
  roomCodeAssets.set("/hick_editor_room/hick_editor_bg.wasm", ["application/wasm", await readFile(binary)]);
}
const http = createHttpServer();
const cacheDir = resolve(output, "vite-cache");
const vite = await createServer({
  configFile: false,
  root: fileURLToPath(new URL(".", import.meta.url)),
  cacheDir,
  // Compile the fixture's React dependencies before comparing any screenshots.
  optimizeDeps: { noDiscovery: true, include: ["react", "react-dom", "react-dom/client", "react/jsx-dev-runtime"] },
  plugins: packagedFixture ? [{
    name: "room-code-wrap-fixture-assets",
    configureServer(server) {
      server.middlewares.use((request, response, next) => {
        const asset = roomCodeAssets.get(request.url?.split("?", 1)[0]);
        if (!asset) { next(); return; }
        response.writeHead(200, { "Content-Type": asset[0] }).end(asset[1]);
      });
    },
  }] : [],
  server: { middlewareMode: true, hmr: { server: http } },
});
http.on("request", vite.middlewares);
await new Promise((resolve, reject) => {
  http.once("error", reject);
  http.listen(replayConfig.uiPort, "127.0.0.1", () => {
    http.off("error", reject);
    resolve();
  });
}).catch(async error => { await vite.close(); await rm(cacheDir, { recursive: true, force: true }); throw error; });
const url = `http://127.0.0.1:${http.address().port}/`;
let browser, clipboardDisplay;
const nativeCompare = process.env.HICKORY_RUST_ROOM_NATIVE_COMPARE;
const roomOnly = process.env.HICKORY_RUST_ROOM_ONLY === "1";

try {
  if (replayConfig.systemClipboard) {
    const xvfb = process.env.HICKORY_RUST_XVFB;
    assert(xvfb, "Supply HICKORY_RUST_XVFB for a private system-clipboard display.");
    clipboardDisplay = spawn(xvfb, ["-displayfd", "3", "-screen", "0", "1280x900x24", "-nolisten", "tcp"],
      { stdio: ["ignore", "ignore", "pipe", "pipe"] });
    clipboardDisplay.stderr.resume();
    process.env.DISPLAY = await new Promise((resolve, reject) => {
      clipboardDisplay.once("error", reject);
      clipboardDisplay.once("exit", code => reject(new Error(`Private clipboard display exited ${code}`)));
      clipboardDisplay.stdio[3].once("data", data => {
        const display = data.toString().trim();
        if (!/^\d+$/.test(display)) reject(new Error("Invalid private Xvfb display number"));
        else resolve(":" + display);
      });
    });
    delete process.env.WAYLAND_DISPLAY;
    process.env.GDK_BACKEND = "x11";
    process.env.XDG_SESSION_TYPE = "x11";
    process.env.MOZ_ENABLE_WAYLAND = "0";
  }
  browser = replayConfig.benchmark ? undefined : await browserType.launch({ headless: !replayConfig.systemClipboard,
    env: replayConfig.systemClipboard ? { ...process.env } : undefined,
    args: replayConfig.systemClipboard && engine === "chromium" ? ["--ozone-platform=x11"] : undefined });
  if (replayConfig.systemClipboard) await verifySystemClipboard();
  else if (replayConfig.benchmark) await verifyBenchmarks();
  else if (replayConfig.verticalRange) await verifyVerticalRange();
  else if (replayConfig.accessibility) await verifyAccessibility();
  else if (process.env.HICKORY_RUST_NATIVE_REPLAY_ONLY === "1") await verifyNativeReplay();
  else if (roomHistoryOnly) await verifyKeyUndo();
  else if (replayConfig.keyUndo) await verifyKeyUndo();
  else if (process.env.HICKORY_RUST_WRAPPED_POINTER_ONLY === "1") await verifyWrappedPointer();
  else if (process.env.HICKORY_RUST_DROP_ONLY === "1") await verifyTextMove();
  else if (process.env.HICKORY_RUST_PROSE_EDIT_ONLY === "1") {
    await verifyProseEdit();
    await verifyProseComposition();
  }
  else if (process.env.HICKORY_RUST_LARGE_INPUT_ONLY === "1") await verifyLargeInput();
  else if (process.env.HICKORY_RUST_INCREMENTAL_OPEN_ONLY === "1") await verifyIncrementalOpen();
  else if (process.env.HICKORY_RUST_WRAP_FONT_ONLY === "1") await verifyWrapFontSize();
  else if (process.env.HICKORY_RUST_WRAP_SCROLL_ONLY === "1") await verifyDeferredWrapScroll();
  else if (process.env.HICKORY_RUST_WRAP_PRIORITY_ONLY === "1") await verifyWrapPriority();
  else if (process.env.HICKORY_RUST_WRAP_ADJACENT_ONLY === "1") await verifyAdjacentWrappedLines();
  else if (process.env.HICKORY_RUST_WRAP_LIMIT_ONLY === "1") await verifyProjectedWrapLimit();
  else if (process.env.HICKORY_RUST_WRAP_OVERSCAN_ONLY === "1") await verifyWrappedOverscan();
  else if (process.env.HICKORY_RUST_WRAP_REUSE_ONLY === "1") await verifyWindowedWrapReuse();
  else if (roomCodeContextOnly) await verifyLargeCodeContext(true);
  else if (process.env.HICKORY_RUST_LARGE_CODE_CONTEXT_ONLY === "1") await verifyLargeCodeContext();
  else if (process.env.HICKORY_RUST_CODE_CONTEXT_ONLY === "1") await verifyCodeContext();
  else if (process.env.HICKORY_RUST_WRAP_ONLY === "1") await verifyWrapping();
  else {
    if (!nativeCompare && !roomOnly) {
      await verifyBrowser();
      await verifyCodeContext();
      await verifyLargeCodeContext();
    }
    if (nativeCompare || roomOnly || process.env.HICKORY_RUST_ROOM_ORIGIN) await verifyRoom();
  }
} finally {
  try {
    await browser?.close();
    await vite.close();
    await new Promise((resolve, reject) => http.close(error => error ? reject(error) : resolve()));
    await rm(cacheDir, { recursive: true, force: true });
  } finally {
    if (clipboardDisplay) {
      if (clipboardDisplay.pid && clipboardDisplay.exitCode === null && clipboardDisplay.signalCode === null) {
        const exited = once(clipboardDisplay, "exit"); clipboardDisplay.kill("SIGTERM"); await exited;
      }
      await writeFile(join(output, "display-cleanup.json"), JSON.stringify({ pid: clipboardDisplay.pid,
        exitCode: clipboardDisplay.exitCode, signal: clipboardDisplay.signalCode }, null, 2));
    }
  }
}

async function verifyProseEdit() {
  const source = "aa bb\r\ncc dddd\neeeeee\r\n\r\nThe next paragraph.";
  const page = await open("wrap-paragraph", source, 420);
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    const [modifier] = await wholeDocumentKeys(page);
    const read = () => page.evaluate(() => window.editorFixture.read(true));
    const original = "aa bb cc dddd eeeeee\n\nThe next paragraph.";
    await assertProjected(field, original);
    await field.focus();
    await field.evaluate(input => {
      const at = input.value.indexOf("cc") + 1;
      input.setSelectionRange(at, at);
    });
    await page.keyboard.insertText("X");
    const edited = source.replace("cc", "cXc");
    assert.equal(await read(), edited);
    assert.equal(await field.inputValue(), original.replace("cc", "cXc"));
    assert.equal(await field.evaluate(node => node.value.slice(node.selectionStart - 1, node.selectionStart + 1)), "Xc");
    await field.press(`${modifier}+z`);
    assert.equal(await read(), source);
    assert.equal(await field.inputValue(), original);
    await field.press(`${modifier}+Shift+z`);
    assert.equal(await read(), edited);
    assert.equal(await field.inputValue(), original.replace("cc", "cXc"));
    await field.press("Enter");
    assert.equal(await read(), edited.replace("cXc", "cX\r\nc"));
    assert.equal(await field.inputValue(), original.replace("cc", "cX c"));
    // An edit in the next paragraph must not drop the first paragraph's layout.
    await field.evaluate(input => input.setSelectionRange(input.value.length, input.value.length));
    await field.press("Enter");
    assert.ok((await field.inputValue()).startsWith(original.replace("cc", "cX c")));
    assert.ok((await read()).endsWith("The next paragraph.\r\n"));

    console.log(`${engine}: retained a folded paragraph during typing, Undo and Redo, and kept it joined when Enter inserted a soft break.`);
  } finally {
    await page.close();
  }
}

async function verifyProseComposition() {
  const source = "aa bb\r\n  cc dddd\neeeeee\r\n\r\nThe next paragraph.";
  const projected = "aa bb   cc dddd eeeeee\n\nThe next paragraph.";
  const page = await open("wrap-paragraph", source, 420);
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    const [modifier] = await wholeDocumentKeys(page);
    const read = () => page.evaluate(() => window.editorFixture.read(true));
    const at = "aa bb".length;
    await assertProjected(field, projected);
    await field.focus();
    await field.evaluate((input, at) => input.setSelectionRange(at, at), at);
    const native = engine === "chromium" ? await page.context().newCDPSession(page) : undefined;
    if (!native) await field.evaluate(input => input.dispatchEvent(new CompositionEvent("compositionstart")));
    let previous = "";
    for (const candidate of ["候補", "  "]) {
      if (native) {
        await native.send("Input.imeSetComposition", { text: candidate, selectionStart: candidate.length, selectionEnd: candidate.length });
      } else {
        await field.evaluate((input, { candidate, at, previous }) => {
          const options = { bubbles: true, data: candidate, inputType: "insertCompositionText", isComposing: true };
          input.dispatchEvent(new InputEvent("beforeinput", options));
          input.setRangeText(candidate, at, at + previous.length, "end");
          input.dispatchEvent(new InputEvent("input", options));
        }, { candidate, at, previous });
      }
      previous = candidate;
      assert.equal(await read(), source, "the source revision must stay private during composition");
      assert.equal(await field.inputValue(), projected.slice(0, at) + candidate + projected.slice(at));
    }
    if (native) await native.send("Input.insertText", { text: previous });
    else await field.evaluate((input, data) => input.dispatchEvent(new CompositionEvent("compositionend", { data })), previous);
    const edited = source.slice(0, at) + previous + source.slice(at);
    assert.equal(await read(), edited, "composition must insert before the authored CRLF");
    await field.press(`${modifier}+z`);
    assert.equal(await read(), source, "one undo removes the entire composition");
    assert.equal(await field.evaluate(input => input.selectionStart), at);
    assert.equal(await field.inputValue(), projected);
    const canceledAt = projected.indexOf("cc");
    await field.evaluate((input, start) => {
      input.setSelectionRange(start, start + 2, "backward");
      input.dispatchEvent(new InputEvent("beforeinput", { bubbles: true, data: null, inputType: "deleteByComposition", isComposing: true }));
      input.setRangeText("", start, start + 2, "end");
      input.dispatchEvent(new InputEvent("input", { bubbles: true, data: null, inputType: "deleteByComposition", isComposing: true }));
    }, canceledAt);
    assert.equal(await read(), source, "pre-compositionstart deletion must remain private");
    await field.evaluate((input, start) => {
      input.dispatchEvent(new CompositionEvent("compositionstart", { data: "cc" }));
      input.setRangeText("u20ac", start, start, "end");
      input.dispatchEvent(new InputEvent("input", { bubbles: true, data: "u20ac", inputType: "insertCompositionText", isComposing: true }));
    }, canceledAt);
    assert.equal(await read(), source, "a selected preedit must remain private");
    await field.evaluate((input, start) => {
      // Chromium/IBus clears its selected draft before reporting cancellation.
      input.setRangeText("", start, start + "u20ac".length, "end");
      input.dispatchEvent(new InputEvent("input", { bubbles: true, data: null, inputType: "insertCompositionText", isComposing: true }));
      input.dispatchEvent(new CompositionEvent("compositionend", { data: "" }));
    }, canceledAt);
    assert.equal(await read(), source, "cancellation must not commit the native selected-text deletion");
    assert.equal(await field.inputValue(), projected);
    assert.deepEqual(await field.evaluate(input => [input.selectionStart, input.selectionEnd, input.selectionDirection]),
      [canceledAt, canceledAt + 2, "backward"], "cancellation restores the directed selection");
    await field.press(`${modifier}+Shift+z`);
    assert.equal(await read(), edited, "cancellation must preserve the existing redo branch");
    await field.press(`${modifier}+z`);
    assert.equal(await read(), source);
    console.log(`${engine}: ${native ? "native" : "replayed"} composition kept folded CRLF source private until a single exact commit and Undo.`);
  } finally {
    await page.close();
  }
}

async function verifyIncrementalOpen() {
  const page = await open("native", "");
  try {
    const result = await page.evaluate(async (demo) => {
      const { loadEditor } = await import("/buffer.ts");
      const open = await loadEditor(await (await fetch("/fixture-editor.wasm")).arrayBuffer());
      const chunk = 128 * 1024;
      // Split before a four-byte scalar, then across a CRLF. The shortened
      // first chunk places the next boundary immediately after the CR.
      const expected = "a".repeat(chunk - 1) + "🌲" + "b".repeat(chunk - 5) + "\r\n" + demo.repeat(256);
      const bytes = new TextEncoder().encode(expected);
      const originalClock = performance.now;
      let tick = 0;
      performance.now = () => tick += 5;
      try {
        let cancelled = false;
        setTimeout(() => { cancelled = true; }, 0);
        const partial = await open.incremental(bytes, () => cancelled);
        partial?.close();

        let yielded = false;
        setTimeout(() => { yielded = true; }, 0);
        const document = await open.incremental(bytes, () => false);
        const snap = document.snapshot();
        const original = open(bytes);
        const baseline = original.snapshot();
        try {
          return { cancelled: cancelled && !partial, yielded,
            exact: snap.read({ start: 0, end: snap.length }) === expected,
            lineIndex: JSON.stringify(snap.line(1)) === JSON.stringify(baseline.line(1)) && snap.lines === baseline.lines };
        } finally {
          baseline.close();
          original.close();
          snap.close();
          document.close();
        }
      } finally {
        performance.now = originalClock;
      }
    }, demo);
    assert.deepEqual(result, { cancelled: true, yielded: true, exact: true, lineIndex: true });
    console.log(engine + ": incremental open yielded, cancelled a partial index, and preserved source and line offsets.");
  } finally {
    await page.close();
  }
}

async function verifyLargeInput() {
  const prefix = "Authored café 🐝\r\n".repeat(3_000);
  const source = prefix + "TAIL";
  const payload = "replacement 😀\r\n".repeat(3_000);
  const page = await open("rust", source);
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    const [modifier, , endKey] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+${endKey}`);
    await page.waitForFunction(() => document.querySelector("textarea").value.endsWith("TAIL"));
    await field.evaluate(input => {
      input.setSelectionRange(input.value.length - 4, input.value.length);
      const events = [];
      window.largeInputEvents = events;
      for (const type of ["beforeinput", "input"]) {
        input.addEventListener(type, event => events.push({ type, kind: event.inputType,
          trusted: event.isTrusted, cancelable: event.cancelable, units: input.value.length }), true);
      }
    });
    await page.keyboard.insertText(payload);
    const events = await page.evaluate(() => window.largeInputEvents);
    const before = events.find(event => event.type === "beforeinput" && event.trusted);
    assert.ok(before, JSON.stringify(events));
    if (before.cancelable) {
      assert.equal(before.kind, "insertText");
      assert.ok(!events.some(event => event.type === "input"), "Rust prevents the oversized native insertion");
    } else {
      // Firefox's automation inserts through the native composition pathway.
      assert.equal(before.kind, "insertCompositionText");
      assert.ok(events.some(event => event.type === "input" && event.trusted));
    }
    assert.ok(events.every(event => event.units <= 32_768), JSON.stringify(events));
    assert.ok(await field.evaluate(input => input.value.length <= 32_768));
    assert.ok(await page.evaluate(() => window.editorFixture.read(true)) === prefix + payload,
      "committed insertion must preserve all Unicode and CRLF bytes");
    await field.press(`${modifier}+z`);
    assert.ok(await page.evaluate(() => window.editorFixture.read(true)) === source, "Undo restores the exact source");
    assert.equal(await field.evaluate(input => input.value.slice(input.selectionStart, input.selectionEnd)), "TAIL");
    console.log(`${engine}: oversized ${before.kind} kept exact source and Undo, with a bounded textarea at observed events.`);
  } finally {
    await page.close();
  }
}

async function verifyWrapFontSize() {
  const source = 'render(first, "quoted, 😀 intact", next); '.repeat(32) + "exactTail";
  for (const mode of ["wrap-prose", "wrap-code"]) {
    const page = await open(mode, source, 420);
    try {
      const field = page.locator("textarea");
      await page.waitForFunction(() => document.querySelector("textarea").value.split("\n").length > 12);
      const baseline = await field.evaluate(input => {
        input.focus({ preventScroll: true });
        input.setSelectionRange(7, 12, "backward");
        return { text: input.value, width: input.clientWidth, direction: input.selectionDirection };
      });
      await field.evaluate(input => input.closest(".rust-editor").style.setProperty("--rust-editor-font-size", "10px"));
      await page.waitForFunction(rows => {
        const count = document.querySelector("textarea").value.split("\n").length;
        return count > 1 && count < rows;
      }, baseline.text.split("\n").length);
      const read = () => field.evaluate(input => ({ text: input.value, width: input.clientWidth,
        selected: input.value.slice(input.selectionStart, input.selectionEnd), direction: input.selectionDirection }));
      const smaller = await read();
      assert.equal(smaller.width, baseline.width);
      assert.ok(smaller.text.split("\n").length > 1);
      assert.equal(smaller.selected, "first");
      assert.equal(smaller.direction, baseline.direction);
      await field.evaluate(input => input.closest(".rust-editor").style.removeProperty("--rust-editor-font-size"));
      await page.waitForFunction(text => document.querySelector("textarea").value === text, baseline.text);
      assert.deepEqual(await read(), { ...baseline, selected: "first" });
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    } finally {
      await page.close();
    }
  }
  console.log(`${engine}: prose and code rewrapped at fixed width, restored the original seams, and kept the directed selection and source.`);
  await verifyWrapReadingAnchor();
}

async function verifyWrapReadingAnchor() {
  const words = Array.from({ length: 130 }, (_, i) => `word${String(i).padStart(3, "0")}`);
  const paragraph = Array.from({ length: 10 }, (_, row) => words.slice(row * 13, row * 13 + 13).join(" ")).join("\r\n");
  const source = paragraph + "\r\n\r\n" + "Following authored line.\r\n".repeat(30);
  const page = await open("wrap-paragraph", source, 380);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(expected => document.querySelector("textarea").value.split("\n\n")[0]
      .trim().split(/\s+/).join(" ") === expected, words.join(" "));
    const position = () => field.evaluate(input => {
      const viewport = input.closest(".rust-editor");
      const top = viewport.scrollTop - input.offsetTop;
      return { text: input.value, row: input.value.split("\n")[Math.floor(top / 18)], inset: top % 18 };
    });
    await field.evaluate(input => { input.closest(".rust-editor").scrollTop = 18 * 13 + 5; });
    const reflow = async change => {
      const original = await position();
      const anchor = original.row.trim().split(/\s+/)[0];
      assert.match(anchor, /^word\d{3}$/);
      assert.equal(original.inset, 5);
      await change();
      await page.waitForFunction(text => document.querySelector("textarea").value !== text, original.text);
      const next = await position();
      assert.ok(next.row.trim().split(/\s+/).includes(anchor), `Expected ${anchor} at the top after reflow, got ${next.row}`);
      assert.equal(next.inset, original.inset);
    };
    await reflow(() => field.evaluate(input => input.closest(".rust-editor").style.setProperty("--rust-editor-font-size", "10px")));
    await reflow(() => page.setViewportSize({ width: 300, height: 216 }));
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: a scrolled, folded paragraph kept its top source word and pixel inset after font and width changes.`);
  } finally {
    await page.close();
  }
}

async function verifyDeferredWrapScroll() {
  const long = 'render(first, "quoted, 🐝 intact", /* protected */ next); '.repeat(1800);
  assert.ok(long.length > 32_768);
  const following = Array.from({ length: 120 }, (_, i) => `Authored row ${i + 1}`).join("\r\n");
  const source = long + "\r\n" + following;
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => Array.from(document.querySelectorAll(".rust-editor-caret-measure"))
      .some(node => node.style.position === "fixed" && node.textContent.length > 512));
    const initial = await field.evaluate(input => {
      const viewport = input.closest(".rust-editor");
      const height = viewport.scrollHeight;
      viewport.scrollTop = 40 * 18 + 5;
      return height;
    });
    const start = performance.now();
    await page.waitForFunction(() => {
      const input = document.querySelector("textarea");
      return input.value.includes("Authored row 40\n") && input.closest(".rust-editor").scrollTop === 725;
    });
    await page.waitForFunction(height => document.querySelector(".rust-editor").scrollHeight > height + 1000,
      initial, { timeout: 25_000 });
    const elapsed = performance.now() - start;
    const reading = await field.evaluate(input => {
      const viewport = input.closest(".rust-editor");
      const y = viewport.scrollTop - input.offsetTop;
      return { row: input.value.split("\n")[Math.floor(y / 18)], inset: y % 18, units: input.value.length };
    });
    assert.deepEqual({ row: reading.row, inset: reading.inset }, { row: "Authored row 40", inset: 5 });
    assert.ok(reading.units <= 32_768);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: wrapped ${long.length} code units in ${Math.round(elapsed)} ms and preserved the source row and inset below.`);
  } finally {
    await page.close();
  }
}

async function verifyWrapPriority() {
  const first = 'firstRender(first, "quoted, 🐝 intact", /* protected */ next); '.repeat(1800);
  const second = "secondRender(alpha, beta, gamma, delta); ".repeat(900);
  const source = [first, ...Array.from({ length: 70 }, (_, i) => `Spacer ${i}`), second,
    ...Array.from({ length: 30 }, (_, i) => `Tail ${i}`)].join("\r\n");
  const destination = 71 * 18 + 3;
  const page = await open("wrap-code", source, 420, page => page.addInitScript(destination => {
    const observe = new MutationObserver(records => {
      for (const { target, addedNodes } of records) {
        if (!(target instanceof HTMLElement) || target.style.position !== "fixed"
          || !target.classList.contains("rust-editor-caret-measure")) continue;
        if (!Array.from(addedNodes).some(node => node.textContent.includes("firstRender("))) continue;
        target.closest(".rust-editor").scrollTop = destination;
        window.didSwitchWrapLine = true;
        observe.disconnect();
        break;
      }
    });
    observe.observe(document, { subtree: true, childList: true });
  }, destination));
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => window.didSwitchWrapLine === true);
    const wrapped = marker => page.waitForFunction(marker => {
      const input = document.querySelector("textarea");
      return input.value.startsWith(marker) && input.value.split("\n").length > 20;
    }, marker, { timeout: 25_000 });
    await wrapped("secondRender(");
    assert.equal(await field.evaluate(input => input.closest(".rust-editor").scrollTop), destination,
      "An offscreen line published its extra height before the newly visible line finished.");
    assert.ok(await field.evaluate(input => input.value.length <= 32_768));
    await field.evaluate(input => { input.closest(".rust-editor").scrollTop = 0; });
    await wrapped("firstRender(");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: prioritized the newly visible long line and wrapped the canceled line when revisiting it.`);
  } finally {
    await page.close();
  }
}

async function verifyAdjacentWrappedLines() {
  const first = "firstRender(alpha, beta, gamma, delta); ".repeat(950);
  const second = "secondRender(alpha, beta, gamma, delta); ".repeat(950);
  const tail = Array.from({ length: 30 }, (_, i) => `Tail ${i}`);
  const source = [first, second, ...tail].join("\r\n");
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => document.querySelector("textarea").value.split("\n").length > 20);
    const before = await field.evaluate((input, remainingRows) => {
      const viewport = input.closest(".rust-editor");
      const height = viewport.scrollHeight;
      const destination = height - (remainingRows + 5) * 18 + 3;
      viewport.scrollTop = destination;
      return { height, destination };
    }, tail.length + 1);
    await page.waitForFunction(height => document.querySelector(".rust-editor").scrollHeight > height + 1000,
      before.height, { timeout: 15_000 });
    const layout = await field.evaluate((input, remainingRows) => {
      const viewport = input.closest(".rust-editor");
      const y = viewport.scrollTop - input.offsetTop;
      const rows = input.value.split("\n");
      const top = Math.floor(y / 18);
      const firstVisible = rows.slice(top, top + remainingRows);
      return { top: viewport.scrollTop, firstVisible, units: input.value.length };
    }, 12);
    assert.equal(layout.top, before.destination);
    assert.match(layout.firstVisible[0], /firstRender|gamma|delta/);
    assert.ok(layout.firstVisible.filter(row => row.includes("secondRender(")).length >= 3,
      JSON.stringify(layout.firstVisible));
    assert.ok(layout.units <= 32_768);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: laid out both neighboring oversized lines in the same bounded input window.`);
  } finally {
    await page.close();
  }
}

async function verifyProjectedWrapLimit() {
  const row = "render(alpha, beta, gamma, delta); ".repeat(28) + "🐝";
  const source = (row + "\r\n").repeat(78) + "Final 🐝 marker";
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => document.querySelector("textarea").value.includes("\n  "));
    const units = await field.evaluate(input => input.value.length);
    assert.ok(units > 30_000 && units <= 32_768, `Projected native window used ${units} UTF-16 units.`);
    const [modifier, , endKey] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+${endKey}`);
    await page.waitForFunction(() => document.querySelector("textarea").value.endsWith("Final 🐝 marker"));
    await page.keyboard.insertText("!");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source + "!");
    await field.press(`${modifier}+z`);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: kept the projected window within its native limit and preserved tail edit and undo.`);
  } finally {
    await page.close();
  }

  const oversized = row.repeat(52) + "Final 🐝 marker";
  const wide = await open("wrap-code", oversized, 3400);
  try {
    const field = wide.locator("textarea");
    await wide.setViewportSize({ width: 3400, height: 1100 });
    await wide.locator("#fixture").evaluate(root => { root.style.height = "100vh"; });
    await wide.waitForFunction(() => document.querySelector("textarea").value.split("\n").length > 50);
    const mounted = () => field.evaluate(input => ({ units: input.value.length, top: input.offsetTop }));
    const first = await mounted();
    assert.ok(first.units > 30_000 && first.units <= 32_768, `Projected oversized window used ${first.units} UTF-16 units.`);
    await field.evaluate(input => { input.closest(".rust-editor").scrollTop = 25 * 18 + 3; });
    await wide.waitForFunction(top => document.querySelector("textarea").offsetTop > top, first.top);
    assert.ok((await mounted()).units <= 32_768);
    assert.equal(await wide.evaluate(() => window.editorFixture.read(true)), oversized);
    console.log(`${engine}: a wide oversized line stayed bounded and mounted new rows at the projected edge.`);
  } finally {
    await wide.close();
  }
}

async function verifyWrappedOverscan() {
  const dense = "render(alpha, beta, gamma, delta); ".repeat(38);
  const targets = Array.from({ length: 30 }, (_, i) => `Target row ${i}`);
  const source = (dense + "\r\n").repeat(24) + targets.join("\r\n");
  assert.ok(source.length < 32_768, "The authored window must fit before wrap separators are counted.");
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => document.querySelector("textarea").value.includes("\n  "));
    const y = await field.evaluate((input, count) => {
      const viewport = input.closest(".rust-editor");
      const y = viewport.scrollHeight - count * 18 + 3;
      viewport.scrollTop = y;
      return y;
    }, targets.length);
    const top = await page.waitForFunction(() => {
      const input = document.querySelector("textarea");
      const viewport = input.closest(".rust-editor");
      const localY = viewport.scrollTop - input.offsetTop;
      const rows = input.value.split("\n");
      const first = Math.floor(localY / 18);
      return rows[first] === "Target row 0" && rows[first + 11] === "Target row 11"
        ? { scroll: viewport.scrollTop, inset: localY % 18, units: input.value.length } : null;
    }, undefined, { timeout: 6_000 });
    const { scroll, inset, units } = await top.jsonValue();
    assert.deepEqual({ scroll, inset }, { scroll: y, inset: 3 });
    assert.ok(units <= 32_768);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    await page.mouse.click(3, 8);
    await page.keyboard.insertText("!");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source.replace("Target row 0", "!Target row 0"));
    const [modifier] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+z`);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: mounted all visible rows when wrapped overscan filled the budget, then edited and restored the top row.`);
  } finally {
    await page.close();
  }
}

async function verifyWindowedWrapReuse() {
  const line = 'render(first, "quoted, 😀 intact", /* protected */ next); '.repeat(700) + "exactTail";
  const source = "Header\r\n" + line;
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    const [modifier, startKey, endKey] = await wholeDocumentKeys(page);
    const go = key => field.press(modifier + "+" + key);
    const wrappedAtTail = marker => page.waitForFunction(tail => {
      const input = document.querySelector("textarea");
      return input.value.endsWith(tail) && input.value.split("\n").length > 20
        && input.closest(".rust-editor").scrollTop > 1000;
    }, marker, { timeout: 25_000 });
    await go(endKey);
    await wrappedAtTail("exactTail");
    await field.evaluate(input => {
      const surface = input.closest(".rust-editor");
      const measuring = Array.from(surface.querySelectorAll(".rust-editor-caret-measure"))
        .find(node => node.style.position === "fixed");
      if (!measuring) throw new Error("The deferred measuring surface is missing");
      window.longWrapMeasurements = 0;
      new MutationObserver(records => {
        for (const record of records) {
          for (const node of record.addedNodes) {
            if (node.textContent.length > 512) window.longWrapMeasurements++;
          }
        }
      }).observe(measuring, { childList: true });
    });
    await go(startKey);
    await page.keyboard.insertText("X");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), "X" + source);
    await go(endKey);
    await wrappedAtTail("exactTail");
    assert.equal(await page.evaluate(() => window.longWrapMeasurements), 0,
      "Editing the header must not reshape the unchanged oversized line.");
    assert.equal(await field.evaluate(input => input.selectionStart), await field.evaluate(input => input.value.length));

    await field.evaluate(input => input.setSelectionRange(input.value.length - "exactTail".length, input.value.length));
    await page.keyboard.insertText("more tail");
    await wrappedAtTail("more tail");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), "X" + source.slice(0, -"exactTail".length) + "more tail");
    assert.ok(await page.evaluate(() => window.longWrapMeasurements > 0),
      "A same-length change inside the line must discard its cached layout.");
  } finally { await page.close(); }
  console.log(engine + ": reused unchanged long-line geometry across an earlier edit and remeasured a same-length change.");
}

// The same authored spelling has different legal wrap points depending on
// its lexical state. Exercise both measurement paths and an opener edit.
async function verifyCodeContext() {
  for (const [openToken, closeToken, repeat] of [["/*", "*/", 7], ['"""', '"""', 7], ["/*", "*/", 142]]) {
    const repeated = "alpha,beta,".repeat(repeat) + "😀tail";
    const source = [openToken, repeated, closeToken, repeated].join("\r\n");
    const page = await open("wrap-code", source, 215);
    try {
      const field = page.getByRole("textbox", { name: "Source editor" });
      const intact = `${openToken}\n${repeated}\n${closeToken}\n`;
      await page.waitForFunction(({ intact, repeated }) => {
        const display = document.querySelector(".rust-editor-field").value;
        return display.startsWith(intact) && display.slice(intact.length).includes("\n")
          && !display.slice(intact.length).includes(repeated);
      }, { intact, repeated });
      const read = () => page.evaluate(() => window.editorFixture.read(true));
      assert.equal(await read(), source);
      if (openToken === "/*" && repeat < 100) {
        await field.focus();
        await field.evaluate((input, end) => input.setSelectionRange(0, end), openToken.length);
        await page.keyboard.insertText("ok");
        await page.waitForFunction(({ repeated }) => {
          const display = document.querySelector(".rust-editor-field").value;
          return display.startsWith("ok\n") && !display.includes(repeated);
        }, { repeated });
        assert.equal(await read(), "ok" + source.slice(openToken.length));
      }
    } finally { await page.close(); }
  }
  const protectedPrefix = "/*\r\n" + "alpha,beta,".repeat(7) + "😀 */";
  const oversized = protectedPrefix + " call(first, second, third);".repeat(700) + "\r\nend";
  const page = await open("wrap-code", oversized, 215);
  try {
    await page.waitForFunction(prefix => {
      const display = document.querySelector(".rust-editor-field").value;
      return display.startsWith(prefix) && display.slice(prefix.length).includes("\n  ");
    }, protectedPrefix.replace("\r\n", "\n"));
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), oversized);
  } finally { await page.close(); }
  console.log(`${engine}: retained multiline code tokens and authored CRLF in immediate, deferred, and oversized layouts.`);
}

// Delay indexing while the user navigates and edits the mounted surface.
// Only the worker for the new source revision may supply lexical geometry.
async function verifyLargeCodeContext(room = false) {
  const marker = "alpha,beta,".repeat(7) + "🐝tail";
  const prefix = marker + "\r\n" + "next(), more();\r\n".repeat(18_000)
    + "/*\r\n" + "quoted, text.\r\n".repeat(25_000);
  const source = prefix + marker + "\r\n*/\r\n" + marker;
  const page = await open(room ? "replica-wrap-code" : "wrap-code", source, 215, page => page.addInitScript(() => {
    const held = [];
    const stopped = new Set();
    const stats = window.codeWrapReplay = { finishes: 0, requests: 0, stopped: 0 };
    const NativeWorker = window.Worker;
    window.Worker = class extends NativeWorker {
      postMessage(message, transfer) {
        if (message.kind === "window") stats.requests++;
        if (message.kind === "finish") {
          stats.finishes++;
          held.push([this, message]);
          return;
        }
        return super.postMessage(message, transfer ?? []);
      }
      terminate() {
        stopped.add(this);
        stats.stopped = stopped.size;
        super.terminate();
      }
    };
    window.releaseCodeIndex = () => {
      for (const [target, message] of held.splice(0)) {
        if (!stopped.has(target)) NativeWorker.prototype.postMessage.call(target, message);
      }
    };
  }));
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    const [modifier, startKey, endKey] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+${endKey}`);
    const intact = "\n" + marker + "\n*/\n";
    await page.waitForFunction(intact => {
      const field = document.querySelector(".rust-editor-field");
      return window.codeWrapReplay.finishes === 1 && !field.value.includes(intact)
        && field.value.endsWith("🐝tail");
    }, intact);
    if (room) assert.equal(await page.evaluate(() => window.editorFixture.peerEdit(0, 0, "!")), true);
    else await page.keyboard.insertText("!");
    await page.waitForFunction(() => window.codeWrapReplay.finishes === 2 && window.codeWrapReplay.stopped >= 1);
    await page.evaluate(() => window.releaseCodeIndex());
    await page.waitForFunction(({ intact, marker, room }) => {
      const field = document.querySelector(".rust-editor-field");
      const at = field.value.indexOf(intact);
      return at >= 0 && !field.value.slice(at + intact.length).includes(marker)
        && field.selectionStart === field.value.length && field.value.endsWith(room ? "🐝tail" : "!");
    }, { intact, marker, room });
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), room ? "!" + source : source + "!");
    await field.press(`${modifier}+${startKey}`);
    await page.waitForFunction(() => window.codeWrapReplay.requests >= 2);
    assert.equal(await page.evaluate(() => window.codeWrapReplay.finishes), 2, "Scrolling reuses the current worker index.");
    assert.equal(await field.evaluate(node => node.selectionStart), 0);
  } finally { await page.close(); }
  console.log(`${engine}: attached multiline wrapping to a ${source.length}-unit code document after a ${room ? "peer" : "local"} edit.`);
}

async function verifyWrapping() {
  const prose = "aa bb cc dddd eeeeee";
  const literal = 'r##"keep "#, 😀 fake(a,b).chain"##';
  const code = "send(first, " + literal + ", last)";
  const prefix = demo.repeat(128) + "\r\n";
  const page = await open("wrap-prose", prefix + prose + "\r\n" + code, 90);
  try {
    const result = await page.evaluate(({ start, prose, code }) => {
      const input = document.querySelector(".rust-editor-field");
      const font = getComputedStyle(input);
      const canvas = document.createElement("canvas").getContext("2d");
      canvas.font = `${font.fontSize} ${font.fontFamily}`;
      const measure = (source) => Array.from({ length: source.length + 1 }, (_, end) => {
        // A prefix inside a surrogate pair has no independent source boundary.
        const high = source.charCodeAt(end - 1);
        const low = source.charCodeAt(end);
        if (high >= 0xd800 && high <= 0xdbff && low >= 0xdc00 && low <= 0xdfff) end--;
        return canvas.measureText(source.slice(0, end)).width;
      });
      const range = { start, end: start + prose.length + 2 };
      const codeRange = { start: range.end, end: range.end + code.length };
      const shape = window.editorFixture.shape;
      const lines = shape(range, { width: canvas.measureText("m".repeat(10)).width, kind: "prose" }, measure);
      const pieces = shape(codeRange, { width: canvas.measureText("m".repeat(23)).width, indent: 8, kind: "code" }, measure);
      const split = codeRange.start + code.indexOf("😀") + 1;
      const invalid = shape({ start: split, end: codeRange.end }, { width: 100, kind: "code" }, measure);
      const multiline = shape({ start, end: codeRange.end }, { width: 100, kind: "code" }, measure);
      const backwards = shape({ start, end: start + 2 }, { width: 100, kind: "prose" }, () => [0, 4, 2]);
      const empty = shape({ start, end: start }, { width: 100, kind: "prose" }, measure);
      const unchanged = window.editorFixture.read(true).slice(start);
      return { lines, pieces, invalid, multiline, backwards, empty, unchanged };
    }, { start: prefix.length, prose, code });
    assert.deepEqual(result.lines.map(row => prose.slice(row.start - prefix.length, row.end - prefix.length)),
      ["aa bb", "cc dddd", "eeeeee"]);
    const codeStart = prefix.length + prose.length + 2;
    assert.equal(result.lines.at(-1).next, codeStart);
    assert(result.pieces.length > 1);
    assert.equal(result.pieces[0].indent, 0);
    assert(result.pieces.slice(1).every(row => row.indent === 8));
    assert(result.pieces.some(row => code.slice(row.start - codeStart, row.end - codeStart).includes(literal)));
    assert.equal(result.pieces.at(-1).next, codeStart + code.length);
    assert.equal(result.invalid, undefined);
    assert.equal(result.multiline, undefined);
    assert.equal(result.backwards, undefined);
    assert.deepEqual(result.empty, [{ start: prefix.length, end: prefix.length, next: prefix.length, indent: 0 }]);
    assert.equal(result.unchanged, prose + "\r\n" + code);
    const input = page.getByRole("textbox", { name: "Source editor" });
    const [modifier, , endKey] = await wholeDocumentKeys(page);
    await input.press(`${modifier}+${endKey}`);
    await page.waitForFunction(() => {
      const field = document.querySelector(".rust-editor-field");
      return field.value.length < 65_536 && field.value.includes("aa bb \ncc dddd \neeeeee")
        && field.selectionStart === field.value.length;
    }, undefined, { timeout: 3000 });
    await page.keyboard.insertText("X");
    assert.equal(await page.evaluate(() => window.editorFixture.read(false)), code + "X");
    await input.press(`${modifier}+z`);
    assert.equal(await page.evaluate(() => window.editorFixture.read(false)), code);
    console.log(`${engine}: mapped measured prose and syntax-aware code rows to exact source near the end of the ${Buffer.byteLength(prefix)}-byte .NET fixture.`);
  } finally { await page.close(); }

  const cluster = "e\u0301";
  const word = cluster.repeat(50);
  const unbroken = await open("wrap-prose", word + "\r\nend", 90);
  try {
    const field = unbroken.getByRole("textbox", { name: "Source editor" });
    await unbroken.waitForFunction(() => document.querySelector(".rust-editor-field").value.split("\n").length > 3);
    const visual = (await field.inputValue()).split("\n");
    assert.equal(visual.pop(), "end");
    assert(visual.every(row => /^(?:e\u0301)+$/u.test(row)));
    assert.equal(visual.join(""), word);
    assert.equal(await unbroken.evaluate(() => window.editorFixture.read(true)), word + "\r\nend");
  } finally { await unbroken.close(); }

  for (const kind of ["prose", "code"]) {
    const piece = kind === "code" ? 'render(first, "quoted, 😀 intact", last); ' : "Amber blue violet and green. ";
    const authored = "Header\r\n" + piece.repeat(300) + "exactTail\r\nFollowing line.";
    const page = await open(`wrap-${kind}`, authored, 420);
    try {
      const field = page.getByRole("textbox", { name: "Source editor" });
      await field.evaluate(node => {
        node.dataset.sameEditor = "true";
        node.focus();
        assertPending(node);
        function assertPending(input) {
          if (input.value.split("\n").length !== 3) throw new Error("Expected readable text before deferred wrapping");
          const tail = input.value.indexOf("exactTail");
          if (tail < 0) throw new Error("The authored tail is missing from the input");
          input.setSelectionRange(tail, tail);
        }
      });
      await page.keyboard.insertText("X");
      const edited = authored.replace("exactTail", "XexactTail");
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), edited);
      const wrapped = () => page.waitForFunction(() => {
        const input = document.querySelector(".rust-editor-field");
        return input.value.split("\n").length > 40
          && input.value.slice(input.selectionStart).startsWith("exactTail")
          && input.closest(".rust-editor").scrollTop > 1000;
      }, undefined, { timeout: 12_000 }).catch(async error => {
        const state = await field.evaluate(input => ({ rows: input.value.split("\n").length,
          selection: input.selectionStart, tail: input.value.slice(input.selectionStart, input.selectionStart + 24),
          scrollTop: input.closest(".rust-editor").scrollTop, inputLeft: input.scrollLeft,
          measuring: Array.from(input.closest(".rust-editor").querySelectorAll(".rust-editor-caret-measure"), node => node.textContent.length) }));
        throw new Error(`${kind} deferred wrapping: ${JSON.stringify(state)}`, { cause: error });
      });
      await wrapped();
      const narrowRows = (await field.inputValue()).split("\n").length;
      await page.setViewportSize({ width: 760, height: 216 });
      await page.waitForFunction(narrow => document.querySelector(".rust-editor-field").value.split("\n").length < narrow
        && document.querySelector(".rust-editor-field").value.split("\n").length > 40, narrowRows);
      await wrapped();
      const wideRows = (await field.inputValue()).split("\n").length;
      await field.evaluate(node => {
        node.blur();
        const viewport = node.closest(".rust-editor");
        viewport.scrollTop = viewport.scrollHeight / 2;
      });
      await page.setViewportSize({ width: 460, height: 216 });
      await page.waitForFunction(wide => {
        const input = document.querySelector(".rust-editor-field");
        const viewport = input.closest(".rust-editor");
        const fraction = viewport.scrollTop / viewport.scrollHeight;
        return input.value.split("\n").length > wide && fraction > 0.32 && fraction < 0.68;
      }, wideRows, { timeout: 12_000 }).catch(async error => {
        const state = await field.evaluate(node => ({ rows: node.value.split("\n").length,
          top: node.closest(".rust-editor").scrollTop, height: node.closest(".rust-editor").scrollHeight }));
        throw new Error(`${kind} reading anchor: ${JSON.stringify({ ...state, wideRows })}`, { cause: error });
      });
      assert.equal(await field.getAttribute("data-same-editor"), "true");
      if (kind === "code") {
        const quoted = (await field.inputValue()).match(/"[^"\n]*"/g);
        assert.equal(quoted.length, 300);
        assert(quoted.every(token => token === '"quoted, 😀 intact"'));
      }
      const [modifier] = await wholeDocumentKeys(page);
      await field.press(`${modifier}+z`);
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), authored);
    } finally { await page.close(); }
  }

  for (const kind of ["prose", "code"]) {
    const piece = kind === "code" ? 'render(first, "quoted, 😀 intact", /* protected, .member */ next); ' : "blue violet and amber. ";
    const authored = "Header\r\n" + piece.repeat(kind === "code" ? 720 : 2_000) + "exactTail";
    const windowed = await open(`wrap-${kind}`, authored, 420);
    try {
      const field = windowed.getByRole("textbox", { name: "Source editor" });
      const [modifier, , endKey] = await wholeDocumentKeys(windowed);
      const atTail = node => node.value.slice(0, node.selectionStart).endsWith("exactTail");
      await field.press(`${modifier}+${endKey}`);
      assert(await field.evaluate(atTail), "the horizontal fallback can reach the tail while wrapping runs");
      await windowed.waitForFunction(() => {
        const input = document.querySelector(".rust-editor-field");
        return input.value.split("\n").length > 20 && input.value.endsWith("exactTail")
          && input.closest(".rust-editor").scrollTop > 1_000;
      }, undefined, { timeout: 25_000 }).catch(async error => {
        const state = await field.evaluate(node => ({ rows: node.value.split("\n").length, length: node.value.length,
          scrollTop: node.closest(".rust-editor").scrollTop, width: node.clientWidth, tail: node.value.slice(-40) }));
        throw new Error(`windowed ${kind}: ${JSON.stringify(state)}`, { cause: error });
      });
      assert(await field.evaluate(atTail));
      await field.evaluate(node => {
        const viewport = node.closest(".rust-editor");
        viewport.scrollTop = viewport.scrollHeight / 2;
      });
      await windowed.waitForFunction(() => {
        const input = document.querySelector(".rust-editor-field");
        return input.value.length < 12_000 && input.value.split("\n").length > 20 && !input.value.includes("exactTail");
      });
      const before = await field.evaluate(node => node.closest(".rust-editor").scrollHeight);
      await windowed.setViewportSize({ width: 600, height: 216 });
      await windowed.waitForFunction(previous => {
        const input = document.querySelector(".rust-editor-field");
        const viewport = input.closest(".rust-editor");
        const fraction = viewport.scrollTop / viewport.scrollHeight;
        return viewport.scrollHeight < previous && fraction > 0.32 && fraction < 0.68
          && input.value.split("\n").length > 20 && !input.value.includes("exactTail");
      }, before, { timeout: 25_000 });
      if (kind === "code") {
        const display = await field.inputValue();
        assert(display.startsWith("  "), "the first mounted continuation keeps its indentation");
        assert(display.includes('"quoted, 😀 intact"'));
        assert(display.includes("/* protected, .member */"));
        for (const row of display.split("\n")) {
          assert.equal((row.match(/"/g)?.length ?? 0) % 2, 0);
          assert.equal(row.includes("/*"), row.includes("*/"));
        }
      }
      await field.press(`${modifier}+a`);
      const copied = await field.evaluate(node => {
        const data = new DataTransfer();
        const event = new ClipboardEvent("copy", { cancelable: true });
        Object.defineProperty(event, "clipboardData", { value: data });
        node.dispatchEvent(event);
        return data.getData("text/plain");
      });
      assert.equal(copied, authored);
      await field.press(`${modifier}+${endKey}`);
      assert(await field.evaluate(atTail));
      await windowed.keyboard.insertText("!");
      assert.equal(await windowed.evaluate(() => window.editorFixture.read(true)), authored + "!");
      await field.press(`${modifier}+z`);
      assert.equal(await windowed.evaluate(() => window.editorFixture.read(true)), authored);
      console.log(`${engine}: wrapped a ${authored.length}-unit ${kind} line with bounded native input, anchored resize, source copy and undo.`);
    } finally { await windowed.close(); }
  }

  const original = prose + "\r\nlast 😀";
  const editor = await open("wrap-prose", original, 90);
  try {
    const input = editor.getByRole("textbox", { name: "Source editor" });
    await assertProjected(input, "aa bb \ncc dddd \neeeeee\nlast 😀");
    await input.focus();
    await input.evaluate(node => node.setSelectionRange(1, 1));
    await input.press("Shift+ArrowDown");
    assert(await input.evaluate(node => node.selectionStart === 1 && node.selectionEnd > node.value.indexOf("\n")));
    const bounds = await input.boundingBox();
    await editor.mouse.click(bounds.x + 10, bounds.y + 25);
    const local = await input.evaluate(node => node.selectionStart);
    assert(local > "aa bb ".length && local <= "aa bb \ncc".length);
    const offset = local - 1;
    await editor.keyboard.insertText("X");
    const [modifier] = await wholeDocumentKeys(editor);
    const read = () => editor.evaluate(() => window.editorFixture.read(true));
    assert.equal(await read(), original.slice(0, offset) + "X" + original.slice(offset));
    await input.press(`${modifier}+z`);
    assert.equal(await read(), original);
    await assertProjected(input, "aa bb \ncc dddd \neeeeee\nlast 😀");
    await input.evaluate(node => {
      const seam = node.value.indexOf("\n") + 1;
      node.setSelectionRange(seam, seam);
    });
    await input.press("Backspace");
    assert.equal(await read(), original.replace("bb cc", "bbcc"));
    await input.press(`${modifier}+z`);
    assert.equal(await read(), original);
    const copied = await input.evaluate(node => {
      node.setSelectionRange(0, node.value.length);
      const data = new DataTransfer();
      const event = new ClipboardEvent("copy", { cancelable: true });
      Object.defineProperty(event, "clipboardData", { value: data });
      node.dispatchEvent(event);
      return data.getData("text/plain");
    });
    assert.equal(copied, original);
    await editor.setViewportSize({ width: 400, height: 216 });
    await assertProjected(input, original.replace("\r\n", "\n"));
    assert.equal(await read(), original);
  } finally { await editor.close(); }

  const codeEditor = await open("wrap-code", code, 195);
  try {
    const value = await codeEditor.getByRole("textbox", { name: "Source editor" }).inputValue();
    assert.match(value, /\n {2}/);
    assert(value.split("\n").some(row => row.includes(literal)));
    assert.equal(await codeEditor.evaluate(() => window.editorFixture.read(true)), code);
  } finally { await codeEditor.close(); }
  const authored = "aa bb\r\ncc dddd\neeeeee";
  const paragraphPage = await open("wrap-paragraph", authored + "\r\n\r\nThe next paragraph.", 400);
  try {
    const input = paragraphPage.getByRole("textbox", { name: "Source editor" });
    await assertProjected(input, "aa bb cc dddd eeeeee\n\nThe next paragraph.");
    await paragraphPage.setViewportSize({ width: 90, height: 216 });
    await paragraphPage.waitForFunction(() => document.querySelector(".rust-editor-field").value
      .startsWith("aa bb \ncc dddd \neeeeee\n\n"));
    const [modifier] = await wholeDocumentKeys(paragraphPage);
    await input.focus();
    await input.evaluate(node => {
      const at = node.value.indexOf("cc");
      node.setSelectionRange(at, at);
    });
    await input.press("Backspace");
    const read = () => paragraphPage.evaluate(() => window.editorFixture.read(true));
    assert.equal(await read(), authored.replace("\r\n", "") + "\r\n\r\nThe next paragraph.");
    await input.press(`${modifier}+z`);
    assert.equal(await read(), authored + "\r\n\r\nThe next paragraph.");
  } finally { await paragraphPage.close(); }
  console.log(`${engine}: exercised live balanced rows, continuation hit testing, edit and undo, seam deletion, source copy, and resize.`);
}

async function assertProjected(input, expected) {
  await input.page().waitForFunction(value => document.querySelector(".rust-editor-field").value === value,
    expected, { timeout: 3000 }).catch(async () => assert.equal(await input.inputValue(), expected));
  assert.equal(await input.inputValue(), expected);
}

async function wholeDocumentKeys(page) {
  const apple = await page.evaluate(() => /Mac|iPhone|iPad|iPod/.test(navigator.platform));
  return apple ? ["Meta", "ArrowUp", "ArrowDown"] : ["Control", "Home", "End"];
}

async function verifyTextMove() {
  const authored = "Start café🐝\r\nsecond\r\nthird target\r\n";
  const selected = "café🐝\r\n";
  const from = authored.indexOf(selected);
  const drop = authored.indexOf(" target");
  const moved = authored.slice(0, from) + authored.slice(from + selected.length, drop) + selected + authored.slice(drop);
  const evidence = [];
  for (const mode of ["native", "rust"]) {
    const page = await open(mode, authored);
    try {
      const input = page.getByRole("textbox", { name: "Source editor" });
      const points = await input.evaluate((field, { from, length }) => {
        field.focus();
        field.setSelectionRange(from, from + length, "forward");
        window.dragSourceStates = [];
        field.addEventListener("input", event => {
          if (event.inputType === "deleteByDrag" || event.inputType === "insertFromDrop") {
            window.dragSourceStates.push([event.inputType, window.editorFixture.read(true)]);
          }
        });
        const style = getComputedStyle(field);
        const measure = document.createElement("canvas").getContext("2d");
        measure.font = style.font;
        const rect = field.getBoundingClientRect();
        const left = rect.left + parseFloat(style.paddingLeft);
        const width = text => measure.measureText(text).width;
        return { start: [left + width("Start ca"), rect.top + 9], end: [left + width("third"), rect.top + 45] };
      }, { from, length: selected.replaceAll("\r\n", "\n").length });
      await page.mouse.move(...points.start);
      await page.mouse.down();
      await page.mouse.move(...points.end, { steps: 12 });
      await page.mouse.move(...points.end);
      await page.mouse.up();
      const state = () => input.evaluate(field => ({
        value: field.value, selection: [field.selectionStart, field.selectionEnd, field.selectionDirection],
      }));
      evidence.push(await state());
      assert.equal(evidence.at(-1).value, moved.replaceAll("\r\n", "\n"));
      if (mode === "rust") {
        const read = () => page.evaluate(() => window.editorFixture.read(true));
        assert.deepEqual(await page.evaluate(() => window.dragSourceStates), [["deleteByDrag", authored], ["insertFromDrop", moved]]);
        assert.equal(await read(), moved);
        const [modifier] = await wholeDocumentKeys(page);
        await input.press(`${modifier}+z`);
        assert.equal(await read(), authored);
        await input.press(`${modifier}+Shift+z`);
        assert.equal(await read(), moved);
      }
    } finally { await page.close(); }
  }
  assert.deepEqual(evidence[1], evidence[0]);
  console.log(`${engine}: matched the native drop and selection, kept the move atomic, and restored exact source with Undo and Redo.`);
}

</webhost:copy>

## Compare typing commands with the stock engine

Send the same keys to a stock textarea and the embedded editor. Capture text
and directed selections after editing, four Undo commands and four Redo
commands, so exhausted history must leave the state alone. In the Yrs variant,
a second replica must receive each input packet immediately and agree after
every captured state. The stock trace defines the expected engine behavior.

<webhost:copy id="editor-browser-history-replay">
async function verifyKeyUndo() {
  const cases = [
    { name: "typing", source: "", actions: [["type", "red green"]] },
    { name: "return", source: "", actions: [["type", "red"], ["press", "Enter"], ["type", "blue"]] },
    { name: "backspace", source: "red green", actions: [["press", "Backspace"], ["press", "Backspace"]] },
    { name: "delete", source: "red green", at: 0, actions: [["press", "Delete"], ["press", "Delete"]] },
    { name: "replacement", source: "red green", range: [4, 9], actions: [["type", "blue"]] },
    { name: "backward-replacement", source: "red green", range: [4, 9], direction: "backward", actions: [["type", "blue"]] },
    { name: "selected-backspace", source: "red green", range: [4, 9], actions: [["press", "Backspace"], ["press", "Backspace"]] },
    { name: "selected-delete", source: "red green blue", range: [4, 9], actions: [["press", "Delete"], ["press", "Delete"]] },
    { name: "word-backspace", source: "red green blue", actions: [["press", "Control+Backspace"], ["press", "Control+Backspace"]] },
    { name: "word-delete", source: "red green blue", at: 0, actions: [["press", "Control+Delete"], ["press", "Control+Delete"]] },
    { name: "navigation", source: "", actions: [["type", "red"], ["press", "ArrowLeft"], ["press", "ArrowRight"], ["type", "blue"]] },
    { name: "change-direction", source: "", actions: [["type", "red"], ["press", "Backspace"], ["press", "Backspace"]] },
  ];
  const evidence = [];
  for (const scenario of cases) {
    const pair = { name: scenario.name };
    for (const mode of ["native", "rust"]) {
      const page = await open(mode === "rust" && roomHistoryOnly ? "replica-history" : mode, scenario.source);
      try {
        const input = page.getByRole("textbox", { name: "Source editor" });
        const [modifier] = await wholeDocumentKeys(page);
        await input.focus();
        await input.evaluate((field, { range, direction }) => field.setSelectionRange(...range, direction), {
          range: scenario.range ?? [scenario.at ?? scenario.source.length, scenario.at ?? scenario.source.length],
          direction: scenario.direction ?? "forward",
        });
        for (const [action, value] of scenario.actions) {
          if (action === "type") await input.pressSequentially(value);
          else await input.press(value);
        }
        if (mode === "rust" && roomHistoryOnly) {
          const expected = scenario.actions.reduce((count, [action, value]) => count +
            (action === "type" ? value.length : /^(Backspace|Delete|Enter|Control\+(Backspace|Delete))$/.test(value) ? 1 : 0), 0);
          assert.equal(await page.evaluate(() => window.editorFixture.peerUpdateCount()), expected,
            `Grouping delayed or combined the individual peer updates for ${scenario.name}`);
        }
        const states = [];
        const capture = async action => {
          const state = await input.evaluate(field => ({ text: field.value,
            selection: [field.selectionStart, field.selectionEnd, field.selectionDirection] }));
          assert.equal(await page.evaluate(() => window.editorFixture.read(true)), state.text);
          if (mode === "rust" && roomHistoryOnly)
            assert.equal(await page.evaluate(() => window.editorFixture.peerSource()), state.text);
          states.push({ action, ...state });
        };
        await capture("edited");
        for (let i = 0; i < 4; i++) { await input.press(`${modifier}+z`); await capture("undo"); }
        for (let i = 0; i < 4; i++) { await input.press(`${modifier}+Shift+z`); await capture("redo"); }
        pair[mode] = states;
      } finally { await page.close(); }
    }
    evidence.push(pair);
  }
  await writeFile(join(output, "key-undo.json"), JSON.stringify({ engine, version: browser.version(), collaborative: roomHistoryOnly, cases: evidence }, null, 2));
  for (const pair of evidence) assert.deepEqual(pair.rust, pair.native, `Native history differs for ${pair.name}`);
  console.log(`${engine}: matched native history text and directed selections in ${cases.length} key sequences.`);
}

</webhost:copy>

The focused benchmark uses three fresh browser processes per input and five
native seek/type/wheel/resize samples per process. Start operation clocks at the
captured native event and finish after two animation frames. These intervals
include automation scheduling after event dispatch; they are not compositor or
hardware presentation receipts. Keep Node file reads and browser source fetches
separate from buffer construction, and retain each operation rather than only
an average. Linux process-family RSS includes the owned browser and descendants,
counts shared pages in each process, and excludes Node/Vite. Sample it before
full-source hashing and screenshots. It is an observed working set, not a
continuous peak or proportional-set-size measurement.

The focused `HICKORY_RUST_VERTICAL_RANGE_ONLY=1` replay uses uniquely numbered
million-row source to check proportional scrollbar navigation, four native rows
per 72-pixel wheel delta, a retained reading inset across width changes, pointer
insertion mapped back to CRLF source, exact Undo and backward global Copy across
resize. Captures retain native text and geometry alongside the expected source
hash. Copy uses the private ClipboardEvent payload, not the system clipboard.

Each run verifies bounded native text, real wheel movement, caret context through
resize and exact final UTF-8 source after local Undo. Failures retain the last
per-process JSON; never replay a failed edit as a measurement retry. Plain
unwrapped source measurements do not establish balanced/rich-mode performance.
Use `HICKORY_RUST_BENCHMARK_ONLY=1`; the optional
`HICKORY_RUST_BENCHMARK_INPUT` selects one named workload for investigation.

<webhost:copy id="editor-browser-large-range-replays">
async function verifyVerticalRange() {
  const source = Array.from({ length: 1_000_000 }, (_, i) => `row ${String(i).padStart(7, "0")} café 😀\r\n`).join("") + "document tail";
  const expected = createHash("sha256").update(source).digest("hex");
  const page = await open("benchmark", source);
  const records = [];
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    await field.evaluate(input => { window.retainedEditorNode = input; });
    const settle = () => page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
    async function record(label) {
      const state = await field.evaluate(input => {
        const viewport = input.closest(".rust-editor");
        const localY = viewport.getBoundingClientRect().top - input.getBoundingClientRect().top + input.scrollTop;
        const row = Math.floor((localY + 0.01) / 18);
        return { sameNode: input === window.retainedEditorNode, units: input.value.length, value: input.value,
          firstVisible: input.value.split("\n")[row], inset: localY - row * 18,
          physicalTop: viewport.scrollTop, physicalHeight: viewport.scrollHeight,
          selection: [input.selectionStart, input.selectionEnd, input.selectionDirection] };
      });
      records.push({ label, ...state });
      await writeFile(join(output, "vertical-range.json"), JSON.stringify({ engine, version: browser.version(), records }, null, 2));
      await page.locator("#fixture").screenshot({ path: join(output, `range-${label}.png`), caret: "hide" });
      assert.equal(state.sameNode, true);
      assert.ok(state.units <= 32768 && state.physicalHeight <= 8_000_001);
      return state;
    }
    const hash = copied => field.evaluate(async (input, copied) => {
      let text;
      if (copied) {
        const clipboardData = new DataTransfer();
        const event = new ClipboardEvent("copy", { bubbles: true, cancelable: true });
        Object.defineProperty(event, "clipboardData", { value: clipboardData });
        input.dispatchEvent(event);
        text = clipboardData.getData("text/plain");
      } else text = window.editorFixture.read(true);
      const bytes = new TextEncoder().encode(text);
      return Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", bytes)), byte => byte.toString(16).padStart(2, "0")).join("");
    }, copied);
    await field.focus();
    const [modifier, home, end] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+${end}`);
    await settle();
    assert.ok((await record("end")).value.endsWith("document tail"));
    await page.keyboard.insertText("x");
    assert.equal(await hash(false), createHash("sha256").update(source + "x").digest("hex"));
    await field.press(`${modifier}+z`);
    assert.equal(await hash(false), expected);
    await field.evaluate(input => { const v = input.closest(".rust-editor"); v.scrollTop = (v.scrollHeight - v.clientHeight) / 2; });
    await settle();
    const middle = await record("middle");
    const row = Number(middle.firstVisible.match(/^row (\d+)/)?.[1]);
    assert.ok(Math.abs(row - 500_000) < 10, "The physical scrollbar did not reach the middle source rows.");
    await page.mouse.move(200, 100);
    await page.mouse.wheel(0, 72);
    await settle();
    const wheel = await record("wheel");
    assert.equal(Number(wheel.firstVisible.match(/^row (\d+)/)?.[1]), row + 4);
    assert.ok(Math.abs(wheel.inset - middle.inset) < 0.1, "Wheel delta lost its native pixel size.");
    await page.mouse.wheel(0, 5);
    await settle();
    const inset = await record("inset");
    await page.setViewportSize({ width: 420, height: 216 });
    await settle();
    const resized = await record("resize");
    assert.equal(resized.firstVisible, inset.firstVisible);
    assert.ok(Math.abs(resized.inset - inset.inset) < 0.1);
    await page.mouse.click(16, 45);
    const local = await field.evaluate(input => ({ value: input.value, at: input.selectionStart, end: input.selectionEnd }));
    assert.equal(local.at, local.end);
    const first = source.indexOf(local.value.split("\n")[0] + "\r\n");
    assert.ok(first >= 0);
    const at = first + local.value.slice(0, local.at).replaceAll("\n", "\r\n").length;
    await page.keyboard.insertText("x");
    assert.equal(await hash(false), createHash("sha256").update(source.slice(0, at) + "x" + source.slice(at)).digest("hex"));
    await field.press(`${modifier}+z`);
    assert.equal(await hash(false), expected);
    await field.press(`${modifier}+${end}`);
    await field.press(`${modifier}+Shift+${home}`);
    await settle();
    assert.equal(await hash(true), expected, "Backward global Copy lost authored CRLF/Unicode source.");
    await page.setViewportSize({ width: 560, height: 216 });
    await settle();
    assert.equal(await hash(true), expected, "Resize lost the parked source selection.");
    assert.equal((await record("backward-selection")).selection[2], "backward");
    await field.press(`${modifier}+${home}`);
    await settle();
    assert.ok((await record("home")).value.startsWith("row 0000000"));
    assert.equal(await hash(false), expected);
    console.log(`${engine}: virtual vertical range retained native wheel units, reading inset, mapped pointer edits, global Copy and exact Undo.`);
  } finally { await page.close(); }
}

async function verifyBenchmarks() {
  assert.equal(process.platform, "linux", "Process-family RSS observations currently require Linux /proc.");
  const requested = process.env.HICKORY_RUST_BENCHMARK_INPUT;
  const definitions = {
    blazor: () => demo,
    scaled: () => demo.repeat(128),
    "many-lines": () => "row café 🐝\r\n".repeat(1_000_000),
    unicode: () => "😀 café 🐝".repeat(1_000_000),
  };
  assert(!requested || Object.hasOwn(definitions, requested), "Select blazor, scaled, many-lines or unicode.");
  const summary = { engine, version: undefined, runs: [] };
  const digest = source => createHash("sha256").update(source).digest("hex");
  async function memory(pid) {
    const { stdout } = await promisify(execFile)("ps", ["-eo", "pid=,ppid="]);
    const rows = stdout.trim().split("\n").map(row => row.trim().split(/\s+/).map(Number));
    const family = new Set([pid]);
    for (let changed = true; changed;) {
      changed = false;
      for (const [child, parent] of rows) if (family.has(parent) && !family.has(child)) { family.add(child); changed = true; }
    }
    const processes = (await Promise.all([...family].map(async pid => {
      try {
        const status = await readFile(`/proc/${pid}/status`, "utf8");
        const read = name => Number(status.match(new RegExp(`^${name}:\\s+(\\d+)`, "m"))?.[1] ?? 0);
        return { pid, rssKiB: read("VmRSS"), highWaterKiB: read("VmHWM") };
      } catch (error) { if (error.code === "ENOENT" || error.code === "ESRCH") return; throw error; }
    }))).filter(Boolean);
    assert(processes.some(row => row.pid === pid), "The owned browser process vanished.");
    return { rssKiB: processes.reduce((sum, row) => sum + row.rssKiB, 0), processes };
  }
  for (const [name, construct] of Object.entries(definitions)) {
    if (requested && name !== requested) continue;
    const input = join(output, name + ".txt");
    await writeFile(input, construct());
    for (let run = 0; run < 3; run++) {
      const started = performance.now();
      const source = await readFile(input, "utf8");
      const fileReadMs = performance.now() - started;
      const expected = digest(source);
      const result = { name, run, bytes: Buffer.byteLength(source), units: source.length, sha256: expected, fileReadMs, operations: [], memory: [] };
      const save = () => writeFile(join(output, `${name}-${run}.json`), JSON.stringify(result, null, 2));
      const server = await browserType.launchServer();
      try {
        browser = await browserType.connect(server.wsEndpoint());
        summary.version = browser.version();
        result.memory.push({ at: "baseline", ...await memory(server.process().pid) });
        const page = await open("benchmark", source);
        const errors = [];
        page.on("pageerror", error => errors.push(error.message));
        result.open = await page.evaluate(() => window.editorFixture.benchmark);
        result.memory.push({ at: "open", ...await memory(server.process().pid) });
        const field = page.getByRole("textbox", { name: "Source editor" });
        await field.focus();
        const [modifier, home, end] = await wholeDocumentKeys(page);
        const frame = () => page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
        async function measure(kind, event, action) {
          await page.evaluate(event => {
            window.benchmarkStart = undefined;
            const target = event === "resize" ? window : document.querySelector(event === "wheel" ? ".rust-editor" : "textarea");
            target.addEventListener(event, () => { window.benchmarkStart = performance.now(); }, { once: true, capture: true });
          }, event);
          await action();
          const elapsedMs = await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(() => {
            if (window.benchmarkStart === undefined) resolve(null);
            else resolve(performance.now() - window.benchmarkStart);
          }))));
          assert.notEqual(elapsedMs, null, `No native ${event} arrived for ${kind}.`);
          result.operations.push({ kind, elapsedMs });
          result.memory.push({ at: kind, ...await memory(server.process().pid) });
          assert.ok(await field.evaluate(input => input.value.length <= 32768), "Native window exceeded its bound.");
          await save();
        }
        const position = () => field.evaluate(input => {
          const viewport = input.closest(".rust-editor");
          return { x: viewport.scrollLeft + input.scrollLeft, y: viewport.scrollTop + input.scrollTop,
            width: viewport.clientWidth, selection: [input.selectionStart, input.selectionEnd, input.selectionDirection],
            before: input.value.slice(Math.max(0, input.selectionStart - 32), input.selectionStart),
            after: input.value.slice(input.selectionEnd, input.selectionEnd + 32) };
        });
        await save();
        for (let sample = 0; sample < 5; sample++) {
          await measure("seek", "keydown", () => field.press(`${modifier}+${sample % 2 ? home : end}`));
          await field.press(`${modifier}+${end}`);
          await frame();
          const tail = source.slice(-64).replaceAll("\r\n", "\n");
          assert.ok((await field.inputValue()).endsWith(tail), "Seek did not expose the source tail.");
          await measure("type", "beforeinput", () => page.keyboard.insertText("x"));
          assert.ok((await field.inputValue()).endsWith(tail + "x"));
          await field.press(`${modifier}+z`);
          await frame();
          assert.ok((await field.inputValue()).endsWith(tail), "Undo did not restore the tail.");
          const beforeScroll = await position();
          await page.mouse.move(200, 100);
          await measure("scroll", "wheel", () => page.mouse.wheel(name === "unicode" ? -72 : 0, name === "unicode" ? 0 : -72));
          const afterScroll = await position();
          assert.ok(beforeScroll.x !== afterScroll.x || beforeScroll.y !== afterScroll.y, "Wheel did not move the mounted viewport.");
          await field.press(`${modifier}+${end}`);
          await frame();
          const beforeResize = await position();
          await measure("resize", "resize", () => page.setViewportSize({ width: sample % 2 ? 560 : 420, height: 216 }));
          const afterResize = await position();
          assert.equal(afterResize.width, sample % 2 ? 560 : 420);
          assert.deepEqual([afterResize.before, afterResize.after], [beforeResize.before, beforeResize.after], "Resize moved the source caret.");
        }
        // Hash after memory/timing capture so full-source verification allocations
        // cannot inflate the reported browser working set.
        const actual = await page.evaluate(async () => {
          const bytes = new TextEncoder().encode(window.editorFixture.read(true));
          return Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", bytes)), byte => byte.toString(16).padStart(2, "0")).join("");
        });
        assert.equal(actual, expected, "Final source bytes changed during the benchmark.");
        assert.deepEqual(errors, []);
        result.sourceExact = true;
        result.maxObservedRssKiB = Math.max(...result.memory.map(row => row.rssKiB));
        await page.locator("#fixture").screenshot({ path: join(output, `${name}-${run}.png`), caret: "hide" });
        await save();
        summary.runs.push({ ...result, memory: undefined });
        await writeFile(join(output, "benchmark.json"), JSON.stringify(summary, null, 2));
        console.log(`${engine}: ${name} process ${run + 1}/3 passed, ${result.bytes} bytes, max observed family RSS ${result.maxObservedRssKiB} KiB.`);
      } catch (error) {
        result.failure = String(error.stack ?? error);
        const page = browser?.contexts().flatMap(context => context.pages()).at(-1);
        if (page) {
          result.failureState = await page.evaluate(() => {
            const input = document.querySelector("textarea");
            const viewport = input.closest(".rust-editor");
            const source = window.editorFixture.read(true);
            return { value: input.value, selection: [input.selectionStart, input.selectionEnd, input.selectionDirection],
              inputTop: input.offsetTop, inputStyle: input.style.cssText, viewportTop: viewport.scrollTop,
              viewportHeight: viewport.scrollHeight, spacerHeight: input.parentElement.style.height,
              sourceLength: source.length, sourceTail: source.slice(-256), firstX: source.indexOf("x") };
          });
          await page.locator("#fixture").screenshot({ path: join(output, `${name}-${run}-failure.png`), caret: "hide" });
        }
        await save();
        throw error;
      } finally {
        await browser?.close();
        browser = undefined;
        await server.close();
      }
    }
  }
}

</webhost:copy>

The remaining native replays compare pixels, keyboard and pointer state, then
exercise source selection, clipboard and history across bounded windows. The
live room replay introduces stalled sockets and checks convergence separately
from the engine's typing-command boundaries.

The Chromium-only accessibility replay reads the browser's actual CDP
Accessibility tree, retaining raw nodes as well as a stable comparison of the
textbox role, name, value and properties. Node IDs are not comparable across
pages; the DOM backend node must remain identical within one mounted editor.
Native keyboard focus, directed selection, insertion, Undo and a read-only
mount exercise the same source in both controls. The readonly fixture option
passes the real React prop rather than altering the mounted DOM behind React.

A long source deliberately exposes only the current native text window to the
accessibility tree. Check its exact value against a stock textarea containing
that window, then navigate to EOF and back while retaining the same native node.
This records the bounded exposure difference rather than claiming whole-source
screen-reader access. CDP snapshots do not prove AT-SPI events or speech output,
and this entry does not substitute DOM-derived ARIA snapshots for Firefox or
WebKit platform accessibility evidence.

Use `HICKORY_RUST_SYSTEM_CLIPBOARD_ONLY=1` and an explicit
`HICKORY_RUST_XVFB` executable for the headed Linux clipboard replay. It also
requires xdotool and /usr/bin/python3 with GI/Gtk 3.0. Clipboard reads wait for
the expected external value without repeating the keyboard action. Spawn a
private display, force the browser's X11 backend (including Chromium Ozone and
Firefox), remove inherited Wayland selection, and verify/focus the mapped private
window before any clipboard action. Send the shortcut keys through X11 itself
so GTK launcher bindings participate, then compare Copy/Cut against an independent GTK
UTF8_STRING reader. Paste from a separate GTK clipboard owner and inspect the
trusted browser paste payload; native textarea newline normalization is recorded
separately from Rust's exact authored source. Observe stock Cut/Paste Undo and Redo after two frames, including trusted input
events and whether each source was recovered. Keep ignored commands or an
anomalous baseline instead of requiring Hickory to reproduce missing history.
Hickory must restore its exact original and pasted branch. Stock readonly Cut
may Copy the selection; record it while requiring Hickory to preserve the
external clipboard owner. Reset that owner before readonly Paste so the guard
always faces different text. Check readonly
Cut/Paste/Copy without replacing the native field. Retain state and screenshots.
The private display and external clipboard owner are reaped on close, keeping
this check isolated from the user's desktop clipboard. This is X11 browser
clipboard evidence, not a Wayland or mobile clipboard receipt.

<webhost:copy id="editor-browser-native-replays">
async function verifyAccessibility() {
  assert.equal(engine, "chromium", "This replay requires Chromium's actual CDP Accessibility tree.");
  const evidence = { engine, version: browser.version(), small: {}, windows: [] };
  async function attach(page, label) {
    const session = await page.context().newCDPSession(page);
    await session.send("Accessibility.enable");
    const { root } = await session.send("DOM.getDocument");
    const { nodeId } = await session.send("DOM.querySelector", { nodeId: root.nodeId, selector: "textarea" });
    const { node } = await session.send("DOM.describeNode", { nodeId });
    const backendNodeId = node.backendNodeId;
    let sequence = 0;
    return async action => {
      const input = page.getByRole("textbox", { name: "Source editor" });
      const dom = await input.evaluate(element => ({
        value: element.value, selection: [element.selectionStart, element.selectionEnd, element.selectionDirection],
        focused: document.activeElement === element, readonly: element.readOnly,
      }));
      const raw = await session.send("Accessibility.getFullAXTree");
      const matches = raw.nodes.filter(node => !node.ignored && node.role?.value === "textbox");
      assert.equal(matches.length, 1, "Exactly one editor must be exposed.");
      const ax = matches[0];
      assert.equal(ax.backendDOMNodeId, backendNodeId, "The mounted native node was replaced.");
      const properties = Object.fromEntries((ax.properties ?? []).map(property => [property.name, property.value.value]));
      const normalized = { role: ax.role.value, name: ax.name?.value, value: ax.value?.value ?? "", properties };
      const prefix = `${label}-${sequence++}-${action}`;
      await writeFile(join(output, prefix + ".json"), JSON.stringify({ raw, normalized, dom }, null, 2));
      await page.locator("#fixture").screenshot({ path: join(output, prefix + ".png"), caret: "hide" });
      assert.equal(normalized.name, "Source editor");
      assert.equal(normalized.value, dom.value, "Accessible value differs from the native window.");
      assert.equal(properties.multiline, true);
      assert.equal(properties.focusable, true);
      assert.equal(properties.readonly, dom.readonly);
      assert.equal(properties.focused === true, dom.focused);
      return { normalized, dom };
    };
  }
  const source = "one café 😀\nsecond line\n";
  for (const readonly of [false, true]) {
    const pair = {};
    for (const mode of ["native", "rust"]) {
      const page = await open(mode + (readonly ? "&readonly=1" : ""), source);
      try {
        // Assigning .value initializes the stock caret at EOF. Compare the
        // same explicit starting selection before driving native focus/keys.
        await page.getByRole("textbox").evaluate(input => input.setSelectionRange(0, 0));
        const capture = await attach(page, `${mode}-${readonly ? "readonly" : "editable"}`);
        const states = [];
        states.push(await capture("initial"));
        await page.keyboard.press("Tab");
        const input = page.getByRole("textbox", { name: "Source editor" });
        assert.equal(await input.evaluate(element => element === document.activeElement), true);
        const [modifier, home] = await wholeDocumentKeys(page);
        await input.press(`${modifier}+${home}`);
        await input.press("Shift+ArrowRight");
        await input.press("Shift+ArrowRight");
        states.push(await capture("selection"));
        await page.keyboard.insertText("X");
        states.push(await capture("input"));
        assert.equal(await page.evaluate(() => window.editorFixture.read(true)), readonly ? source : source.replace("on", "X"));
        await input.press(`${modifier}+z`);
        states.push(await capture("undo"));
        assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
        await input.press("Tab");
        states.push(await capture("blur"));
        pair[mode] = states;
      } finally { await page.close(); }
    }
    assert.deepEqual(pair.rust, pair.native, "Stock and embedded accessible state or selection differ.");
    evidence.small[readonly ? "readonly" : "editable"] = pair;
  }
  const longSource = Array.from({ length: 5000 }, (_, i) => `row ${i} café 😀\n`).join("") + "document tail";
  const page = await open("rust", longSource);
  try {
    const capture = await attach(page, "windowed");
    const input = page.getByRole("textbox", { name: "Source editor" });
    await input.focus();
    const [modifier, home, end] = await wholeDocumentKeys(page);
    for (const location of ["start", "end", "return"]) {
      if (location !== "start") {
        await input.press(`${modifier}+${location === "end" ? end : home}`);
        await page.waitForFunction(atEnd => {
          const value = document.querySelector("textarea").value;
          return atEnd ? value.endsWith("document tail") : value.startsWith("row 0 café 😀\n");
        }, location === "end");
      }
      const actual = await capture(location);
      assert.ok(actual.dom.value.length < longSource.length && actual.dom.value.length <= 32768);
      const native = await open("native", actual.dom.value);
      try {
        await native.getByRole("textbox").focus();
        const read = await attach(native, `window-stock-${location}`);
        const stock = await read(location);
        assert.deepEqual(actual.normalized, stock.normalized);
      } finally { await native.close(); }
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), longSource);
      evidence.windows.push({ location, ...actual });
    }
  } finally { await page.close(); }
  await writeFile(join(output, "accessibility.json"), JSON.stringify(evidence, null, 2));
  console.log(`${engine}: ten stock/embedded accessibility states matched; three bounded windows retained one native node and exact source.`);
}

async function verifySystemClipboard() {
  const gtk = `import gi,json,sys

gi.require_version('Gtk','3.0')
from gi.repository import Gtk,Gdk,GLib
Gtk.init([])
clipboard=Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD)
`;
  const readClipboard = async () => {
    const reply = await promisify(execFile)("/usr/bin/python3", ["-c", gtk + `
value=clipboard.wait_for_contents(Gdk.Atom.intern('UTF8_STRING',False))
print(json.dumps(value.get_data().decode('utf-8') if value is not None else None,ensure_ascii=False))
`], { timeout: 10000 });
    return JSON.parse(reply.stdout);
  };
  const expectClipboard = async expected => {
    let actual;
    for (let attempt = 0; attempt < 30; attempt++) {
      actual = await readClipboard();
      if (actual === expected) return actual;
      await new Promise(resolve => setTimeout(resolve, 30));
    }
    await writeFile(join(output, "clipboard-failure.json"), JSON.stringify({ expected, actual }, null, 2));
    assert.equal(actual, expected, "The independent system clipboard did not reach the expected value");
  };
  const focusWindow = async (page, label) => {
    await page.bringToFront();
    const title = `Clipboard ${label}`;
    await page.evaluate(title => { document.title = title; }, title);
    let window;
    for (let attempt = 0; attempt < 30 && !window; attempt++) {
      const found = await promisify(execFile)("xdotool", ["search", "--onlyvisible", "--name", title]).catch(() => null);
      window = found?.stdout.trim().split("\n")[0];
      if (!window) await page.waitForTimeout(50);
    }
    if (!window) {
      const found = await promisify(execFile)("xdotool", ["search", "--onlyvisible", "--name", ".*"]).catch(error => ({ stdout: "", stderr: String(error) }));
      const windows = [];
      for (const id of found.stdout.trim().split("\n").filter(Boolean).slice(0, 20)) {
        const name = await promisify(execFile)("xdotool", ["getwindowname", id]).catch(() => ({ stdout: "" }));
        windows.push({ id, name: name.stdout.trim() });
      }
      await writeFile(join(output, "window-diagnostic.json"), JSON.stringify({ display: process.env.DISPLAY,
        executable: browserType.executablePath(), windows, error: found.stderr, title: await page.title() }, null, 2));
    }
    assert(window, "The private browser window did not map on X11.");
    await promisify(execFile)("xdotool", ["windowfocus", "--sync", window], { timeout: 5000 });
    await page.waitForFunction(() => document.hasFocus());
  };
  const press = chord => promisify(execFile)("xdotool", ["key", "--clearmodifiers",
    chord.replaceAll("Control", "ctrl").replaceAll("Meta", "super").replaceAll("Shift", "shift")], { timeout: 5000 });
  const providerReply = async provider => {
    let timeout;
    try {
      return await Promise.race([
        once(provider.stdout, "data").then(([data]) => data.toString().trim()),
        once(provider, "exit").then(([code]) => { throw new Error(`GTK clipboard owner exited ${code}`); }),
        new Promise((_, reject) => { timeout = setTimeout(() => reject(new Error("GTK clipboard owner did not respond")), 10000); }),
      ]);
    } finally { clearTimeout(timeout); }
  };
  const authored = "First café 🐝\r\nSecond e\u0301 row\r\n";
  const external = "External α🐝\r\ncombining e\u0301\r\n";
  const normalized = value => value.replace(/\r\n/g, "\n");
  const evidence = { engine, version: browser.version(), display: process.env.DISPLAY, providerPids: [], profiles: [] };
  for (const mode of ["native", "rust"]) {
    const page = await open(mode, authored);
    let provider;
    try {
      await focusWindow(page, mode);
      const input = page.getByRole("textbox", { name: "Source editor" });
      const node = await input.elementHandle();
      await writeFile(join(output, `${mode}-runtime.json`), JSON.stringify({ engine, version: browser.version(),
        display: process.env.DISPLAY, platform: await page.evaluate(() => navigator.platform), input: "X11 xdotool" }, null, 2));
      const original = mode === "native" ? normalized(authored) : authored;
      const [modifier] = await wholeDocumentKeys(page);
      const redoKey = engine === "webkit" ? `${modifier}+Shift+z` : `${modifier}+y`;
      await input.evaluate(element => {
        window.systemInputEvents = [];
        for (const name of ["beforeinput", "input"]) element.addEventListener(name, event =>
          window.systemInputEvents.push({ name, type: event.inputType, trusted: event.isTrusted }));
      });
      const read = () => page.evaluate(() => window.editorFixture.read(true));
      const states = [];
      async function record(action, expected) {
        await page.waitForFunction(value => window.editorFixture.read(true) === value, expected).catch(async error => {
          await writeFile(join(output, `${mode}-${action}-failure.json`), JSON.stringify({ expected,
            actual: await read(), events: await page.evaluate(() => window.systemInputEvents) }, null, 2));
          throw error;
        });
        assert.equal(await read(), expected);
        assert.equal(await input.evaluate((element, before) => element === before, node), true);
        states.push({ action, source: expected, ...await input.evaluate(element => ({
          native: element.value, selection: [element.selectionStart, element.selectionEnd, element.selectionDirection],
        })) });
        await page.locator("#fixture").screenshot({ path: join(output, `${mode}-${action}.png`), caret: "hide" });
      }
      await input.focus();
      await press(`${modifier}+a`);
      await page.waitForFunction(() => {
        const input = document.querySelector(".rust-editor-field");
        return input.selectionStart === 0 && input.selectionEnd === input.value.length;
      });
      await press(`${modifier}+c`);
      const copied = await expectClipboard(original);
      await record("copied", original);
      await press(`${modifier}+x`);
      await expectClipboard(original);
      await record("cut", "");
      await press(`${modifier}+z`);
      await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
      const cutUndone = mode === "native" ? await read() : original;
      assert([original, ""].includes(cutUndone), "Stock Cut Undo produced unexpected source");
      await record("cut-undone", cutUndone);

      provider = spawn("/usr/bin/python3", ["-c", gtk + `
clipboard.set_text(sys.argv[1],-1)
def reset_clipboard(source,condition):
 if not source.readline():return False
 clipboard.set_text(sys.argv[1],-1)
 print('READY',flush=True)
 return True
GLib.io_add_watch(sys.stdin,GLib.IO_IN,reset_clipboard)
print('READY',flush=True)
Gtk.main()
`, external], { stdio: ["pipe", "pipe", "pipe"] });
      evidence.providerPids.push(provider.pid);
      provider.stderr.resume();
      assert.equal(await providerReply(provider), "READY");
      await expectClipboard(external);
      await input.evaluate(element => {
        window.systemPasteEvents = [];
        element.addEventListener("paste", event => window.systemPasteEvents.push({
          trusted: event.isTrusted, text: event.clipboardData?.getData("text/plain"),
        }));
      });
      await press(`${modifier}+a`);
      await press(`${modifier}+v`);
      await page.waitForFunction(() => window.systemPasteEvents.length === 1);
      const [paste] = await page.evaluate(() => window.systemPasteEvents);
      assert.equal(paste.trusted, true);
      assert.equal(normalized(paste.text), normalized(external));
      const pasted = mode === "native" ? normalized(paste.text) : paste.text;
      await record("external-paste", pasted);
      await press(`${modifier}+z`);
      await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
      const pasteUndone = mode === "native" ? await read() : original;
      await record("paste-undone", pasteUndone);
      await press(redoKey);
      await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
      const redone = mode === "native" ? await read() : pasted;
      await record("paste-redone", redone);
      const nativeRedoEvent = await page.evaluate(() => window.systemInputEvents.some(event =>
        event.name === "input" && event.type === "historyRedo" && event.trusted));

      const readonly = await open(`${mode}&readonly=1`, authored);
      let readonlyCutClipboard;
      try {
        await focusWindow(readonly, `${mode}-readonly`);
        const field = readonly.getByRole("textbox", { name: "Source editor" });
        assert.equal(await field.isEditable(), false);
        await field.focus();
        await press(`${modifier}+a`);
        await press(`${modifier}+x`);
        readonlyCutClipboard = await readClipboard();
        if (mode === "rust") assert.equal(readonlyCutClipboard, external, "Read-only Cut replaced the external clipboard owner");
        else assert([external, original].includes(readonlyCutClipboard), "Stock read-only Cut published unexpected text");
        assert.equal(await readonly.evaluate(() => window.editorFixture.read(true)), original);
        const reset = providerReply(provider);
        provider.stdin.write("RESET\n");
        assert.equal(await reset, "READY");
        await expectClipboard(external);
        await press(`${modifier}+v`);
        assert.equal(await readonly.evaluate(() => window.editorFixture.read(true)), original);
        await press(`${modifier}+c`);
        await expectClipboard(original);
        await readonly.locator("#fixture").screenshot({ path: join(output, `${mode}-readonly.png`), caret: "hide" });
      } finally { await readonly.close(); }
      evidence.profiles.push({ mode, copied, external, paste, pasted, redoKey, cutUndone, pasteUndone, redone,
        cutUndoRestoredSource: cutUndone === original, pasteUndoRestoredPrevious: pasteUndone === cutUndone,
        nativeRedoEvent, redoRestoredPaste: (mode === "rust" || nativeRedoEvent) && redone === pasted,
        readonlyCutClipboard, readonlyGuard: true, states,
        inputEvents: await page.evaluate(() => window.systemInputEvents) });
    } finally {
      if (provider && provider.exitCode === null && provider.signalCode === null) {
        const exited = once(provider, "exit"); provider.kill("SIGTERM"); await exited;
      }
      await page.close();
    }
  }
  await writeFile(join(output, "system-clipboard.json"), JSON.stringify(evidence, null, 2));
  console.log(`${engine}: verified system Copy/Cut/Paste and read-only guards; retained stock Redo behavior and required exact Hickory history.`);
}

async function verifyNativeReplay() {
  const evidence = [];
  for (const mode of ["native", "rust"]) {
    const page = await open(mode, "one café 😀\nsecond line\n");
    try {
      const input = page.getByRole("textbox", { name: "Source editor" });
      await input.focus();
      await input.evaluate((element) => element.setSelectionRange(3, 3));
      const steps = [];
      async function record(action) {
        const view = await input.evaluate((element) => ({
          text: element.value,
          selection: [element.selectionStart, element.selectionEnd, element.selectionDirection],
          hover: element.matches(":hover"),
          cursor: getComputedStyle(element).cursor,
        }));
        const source = await page.evaluate(() => window.editorFixture.read(true));
        steps.push({ action, ...view, source });
        await page.locator("#fixture").screenshot({
          path: join(output, `${mode}-${steps.length}.png`),
          caret: "hide",
        });
      }
      await record("initial");
      for (const key of ["x", "ArrowLeft", "Shift+ArrowRight", "Backspace", "Enter"]) {
        await input.press(key);
        await record(key);
      }

      const firstRow = await input.evaluate(element => {
        const style = getComputedStyle(element);
        const rect = element.getBoundingClientRect();
        const canvas = document.createElement("canvas").getContext("2d");
        canvas.font = style.font;
        const left = rect.left + parseFloat(style.paddingLeft);
        return { start: left + 1, end: left + canvas.measureText("one").width - 1,
          y: rect.top + parseFloat(style.paddingTop) + parseFloat(style.lineHeight) / 2 };
      });
      await page.mouse.move(firstRow.start, firstRow.y);
      await record("hover");
      await page.mouse.down();
      await page.mouse.move(firstRow.end, firstRow.y, { steps: 6 });
      await page.mouse.up();
      await record("drag-selection");
      evidence.push(steps);
    } finally { await page.close(); }
  }
  let equalPixels = 0;
  for (let i = 1; i <= evidence[0].length; i++) {
    const native = await readFile(join(output, `native-${i}.png`));
    const rust = await readFile(join(output, `rust-${i}.png`));
    equalPixels += Number(native.equals(rust));
  }
  await writeFile(join(output, "trace.json"), JSON.stringify({ engine, version: browser.version(), native: evidence[0], rust: evidence[1], equalPixels }, null, 2));
  for (const steps of evidence) {
    const hover = steps.find(step => step.action === "hover");
    assert.equal(hover.hover, true);
    const drag = steps.find(step => step.action === "drag-selection");
    assert.ok(drag.selection[0] < drag.selection[1], "Physical drag did not select source text.");
    for (const step of steps) assert.equal(step.source, step.text);
  }
  assert.deepEqual(evidence[0], evidence[1]);
  assert.equal(equalPixels, evidence[0].length);
  console.log(`${engine}: matched ${evidence[0].length} native keyboard, hover and selection states; ${equalPixels} byte-identical PNGs.`);
}

function copySourceSelection(field) {
  return field.evaluate(element => {
    const clipboardData = new DataTransfer();
    const event = new ClipboardEvent("copy", { bubbles: true, cancelable: true });
    Object.defineProperty(event, "clipboardData", { value: clipboardData });
    element.dispatchEvent(event);
    return clipboardData.getData("text/plain");
  });
}

async function verifyWrappedPointer() {
  const point = (field, row, prefix) => field.evaluate((element, { row, prefix }) => {
    const style = getComputedStyle(element);
    const rect = element.getBoundingClientRect();
    const canvas = document.createElement("canvas").getContext("2d");
    canvas.font = style.font;
    return {
      x: rect.left + parseFloat(style.paddingLeft) + canvas.measureText(prefix).width + 1,
      y: rect.top + parseFloat(style.paddingTop) + parseFloat(style.lineHeight) * (row + 0.5),
    };
  }, { row, prefix });
  async function verifyAffinity(page, authored, projection, indent = "") {
    const field = page.locator("textarea");
    const first = projection.split("\n", 1)[0];
    const at = first.length;
    const caret = () => field.evaluate(element => [element.selectionStart, element.selectionEnd]);
    const [modifier] = await wholeDocumentKeys(page);
    for (const upstream of [true, false]) {
      const hit = await point(field, upstream ? 0 : 1, upstream ? first : indent);
      const expected = at + (upstream ? 0 : indent.length + 1);
      await page.mouse.click(hit.x, hit.y);
      assert.deepEqual(await caret(), [expected, expected], "Pointer places the caret on the requested visual row.");
      await page.locator("#fixture").evaluate(async (fixture, taller) => {
        fixture.style.height = taller ? "240px" : "216px";
        await new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
      }, upstream);
      assert.equal(await field.inputValue(), projection, "A height-only resize preserves the soft breaks.");
      assert.deepEqual(await caret(), [expected, expected], "A height-only resize retains the caret's visual row.");
      await page.keyboard.insertText("!");
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), authored.slice(0, at) + "!" + authored.slice(at));
      await page.keyboard.press(modifier + "+z");
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), authored);
      assert.deepEqual(await caret(), [expected, expected], "Undo retains the caret's visual row.");
    }
  }

  const code = "render(alpha,beta,gamma,delta,epsilon,zeta,eta,theta,iota,kappa,lambda);";
  const codePage = await open("wrap-code", code, 246);
  try {
    const field = codePage.locator("textarea");
    await codePage.waitForFunction(() => document.querySelector("textarea").value.includes("\n "));
    const projection = await field.inputValue();
    assert.equal(projection.replace(/\n +/g, ""), code);
    const indent = projection.split("\n")[1].match(/^ +/)[0];
    await verifyAffinity(codePage, code, projection, indent);
  } finally { await codePage.close(); }

  const source = "one café 😀 repeated words and another line of prose " +
    "with several glyphs to select across the continuation";
  const width = 246;
  const wrapped = await open("wrap-prose", source, width);
  try {
    const input = wrapped.locator("textarea");
    await wrapped.waitForFunction(() => document.querySelector("textarea").value.includes("\n"));
    const projection = await input.inputValue();
    assert.equal(projection.replaceAll("\n", ""), source);
    const rows = projection.split("\n");
    const word = rows[1].match(/[a-z]{3,}/i);
    assert.ok(word, "The wrapped continuation must contain a complete word.");
    const wordStart = rows[0].length + 1 + word.index;
    const target = word.index + Math.floor(word[0].length / 2);
    await verifyAffinity(wrapped, source, projection);
    const native = await open("native", projection, width);
    try {
      await native.locator("#fixture").evaluate(element => { element.style.width = "100vw"; });
      const expected = [];
      for (const [page, label] of [[native, "native"], [wrapped, "rust"]]) {
        const field = page.locator("textarea");
        const inspect = async action => {
          const selection = await field.evaluate(element =>
            [element.selectionStart, element.selectionEnd, element.selectionDirection]);
          await page.locator("#fixture").screenshot({ path: join(output, label + "-" + action + ".png"), caret: "hide" });
          return selection;
        };
        const continuation = await point(field, 1, rows[1].slice(0, target));
        await page.mouse.dblclick(continuation.x, continuation.y);
        const selectedWord = await inspect("wrap-word");
        assert.deepEqual(selectedWord.slice(0, 2), [wordStart, wordStart + word[0].length]);
        if (label === "rust") assert.equal(await copySourceSelection(field), word[0]);

        // Start outside the selected word so the pointer begins a new
        // selection instead of dragging the existing text.
        const first = await point(field, 0, rows[0].slice(0, 1));
        await page.mouse.move(first.x, first.y);
        await page.mouse.down();
        await page.mouse.move(continuation.x, continuation.y, { steps: 8 });
        await page.mouse.up();
        const drag = await inspect("wrap-drag");
        assert.ok(drag[0] < rows[0].length && drag[1] > rows[0].length + 1, "The drag must cross a wrap.");
        if (label === "rust") {
          assert.equal(await copySourceSelection(field), projection.slice(drag[0], drag[1]).replaceAll("\n", ""));
          assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
        }
        expected.push([selectedWord, drag]);
      }
      assert.deepEqual(expected[1], expected[0]);
      for (const action of ["wrap-word", "wrap-drag"]) {
        const stock = await readFile(join(output, "native-" + action + ".png"));
        const actual = await readFile(join(output, "rust-" + action + ".png"));
        assert.ok(stock.equals(actual), "The " + action + " viewport differed from the native textarea.");
      }
      const [start, end] = expected[1][1].slice(0, 2).map(offset =>
        projection.slice(0, offset).replaceAll("\n", "").length);
      await wrapped.keyboard.press("Backspace");
      assert.equal(await wrapped.evaluate(() => window.editorFixture.read(true)), source.slice(0, start) + source.slice(end));
      const [modifier] = await wholeDocumentKeys(wrapped);
      await wrapped.keyboard.press(modifier + "+z");
      assert.equal(await wrapped.evaluate(() => window.editorFixture.read(true)), source);
      assert.equal(await copySourceSelection(input), source.slice(start, end));
      console.log(engine + ": retained caret affinity in prose and code, and matched native word and drag captures.");
    } finally { await native.close(); }
  } finally { await wrapped.close(); }
}

async function verifyBrowser() {
  await verifyNativeReplay();
  const mixed = await open("rust", "a😀\r\nb\r\n");
  const input = mixed.getByRole("textbox", { name: "Source editor" });
  await input.focus();
  await input.evaluate((element) => element.setSelectionRange(1, 3));
  await mixed.keyboard.insertText("🐾");
  // This source-mapping witness needs two distinct actions. Navigation ends
  // the typing run; the separate native-history witness checks grouping.
  await input.press("ArrowLeft");
  await input.press("ArrowRight");
  await input.press("Enter");
  assert.equal(await mixed.evaluate(() => window.editorFixture.read(true)), "a🐾\r\n\r\nb\r\n");
  await input.press("Meta+z");
  assert.equal(await mixed.evaluate(() => window.editorFixture.read(true)), "a🐾\r\nb\r\n");
  await input.press("Meta+z");
  assert.equal(await mixed.evaluate(() => window.editorFixture.read(true)), "a😀\r\nb\r\n");
  assert.deepEqual(await input.evaluate((element) => [element.selectionStart, element.selectionEnd]), [1, 3]);
  await input.evaluate((element) => element.dispatchEvent(new InputEvent("beforeinput", {
    inputType: "historyRedo", bubbles: true, cancelable: true,
  })));
  assert.equal(await mixed.evaluate(() => window.editorFixture.read(true)), "a🐾\r\nb\r\n");
  await mixed.close();
  console.log("Replaced a supplementary character and preserved CRLF source.");

  const source = demo.repeat(128) + "\nBrowser workload end";
  const large = await open("rust", source);
  const viewport = large.locator(".rust-editor");
  const largeInput = large.getByRole("textbox", { name: "Source editor" });
  const [modifier, startKey, endKey] = await wholeDocumentKeys(large);
  await largeInput.press(`${modifier}+${endKey}`);
  await large.waitForFunction(() => document.querySelector("textarea").value.endsWith("Browser workload end"));
  assert.ok(await largeInput.evaluate(element => element.selectionStart === element.value.length));
  await largeInput.press(`${modifier}+${startKey}`);
  await large.waitForFunction(start => document.querySelector("textarea").value.startsWith(start), demo.slice(0, 24));
  assert.ok(await largeInput.evaluate(element => element.selectionStart === 0));
  await largeInput.press(`${modifier}+${endKey}`);
  await large.waitForFunction(() => document.querySelector("textarea").value.endsWith("Browser workload end"));
  const units = await largeInput.evaluate((element) => element.value.length);
  assert.ok(units <= 32768);
  const point = await largeInput.evaluate((element) => {
    const frame = element.getBoundingClientRect();
    return { x: frame.left + 3, y: frame.top + ((element.value.match(/\n/g)?.length ?? 0) + 0.5) * 18 };
  });
  await large.mouse.click(point.x, point.y);
  await large.keyboard.press("x");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "xBrowser workload end");
  assert.ok(await largeInput.evaluate((element) => element.value.endsWith("xBrowser workload end")));
  await large.locator("#fixture").screenshot({ path: join(output, "large-tail.png"), caret: "hide" });
  await largeInput.press("ArrowLeft");
  await largeInput.press("ArrowRight");
  await viewport.evaluate((element) => { element.scrollTop = 0; });
  await large.waitForFunction(() => !document.querySelector("textarea").value.includes("Browser workload end"));
  await large.keyboard.press("y");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "xyBrowser workload end");
  await viewport.evaluate((element) => { element.scrollTop = 0; });
  await large.waitForFunction(() => !document.querySelector("textarea").value.includes("Browser workload end"));
  await largeInput.press("Meta+z");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "xBrowser workload end");
  await large.waitForFunction(() => document.querySelector("textarea").value.endsWith("xBrowser workload end"));
  await largeInput.press("Meta+z");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "Browser workload end");
  await largeInput.press("Meta+Shift+z");
  await largeInput.press("Control+y");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "xyBrowser workload end");
  await largeInput.press("Meta+z");
  await large.keyboard.insertText("!");
  await largeInput.press("Meta+Shift+z");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "x!Browser workload end");
  console.log(`Edited the end of ${Buffer.byteLength(source)} bytes with a ${units}-unit native window and resumed the parked caret.`);
  await large.close();

  const middle = 450_000;
  const giantLine = "start" + "a".repeat(middle - 5) + "MIDDLE" + "a".repeat(900_000 - middle - 6) + "🐝tail";
  const following = "after the long line\r\n" + "ordinary row\r\n".repeat(40);
  const giant = await open("rust", giantLine + "\r\n" + following);
  const field = giant.getByRole("textbox", { name: "Source editor" });
  async function expectGiant(expected, stage) {
    const actual = await giant.evaluate(() => window.editorFixture.read(true));
    assert.ok(actual === expected, `${stage}: length ${actual.length}, prefix ${JSON.stringify(actual.slice(0, 12))}, middle ${JSON.stringify(actual.slice(middle - 5, middle + 13))}, end of long row ${JSON.stringify(actual.slice(899_998, 900_021))}`);
  }
  await field.focus();
  assert.ok(await field.evaluate((element) => element.value.length <= 32768 && !element.value.includes("🐝tail")));
  await field.evaluate((element) => element.setSelectionRange(0, 5));
  const giantViewport = giant.locator(".rust-editor");
  await giantViewport.evaluate((element, middle) => {
    const measure = document.querySelector(".rust-editor-caret-measure");
    measure.textContent = "0".repeat(256);
    const width = measure.getBoundingClientRect().width / 256;
    element.scrollLeft = (middle - 20) * width;
  }, middle);
  await giant.waitForFunction(() => {
    const field = document.querySelector("textarea");
    return field.value.includes("MIDDLE") && field.value.length <= 4096;
  });
  assert.equal(await field.evaluate((element) => {
    const data = new DataTransfer();
    const event = new ClipboardEvent("copy", { cancelable: true });
    Object.defineProperty(event, "clipboardData", { value: data });
    element.dispatchEvent(event);
    return data.getData("text/plain");
  }), "start", "panning retains the parked source selection");
  const middlePoint = await field.evaluate((element) => {
    const style = getComputedStyle(element);
    const measure = document.querySelector(".rust-editor-caret-measure");
    const text = document.createTextNode(element.value);
    measure.replaceChildren(text);
    const caret = document.createRange();
    caret.setStart(text, element.value.indexOf("MIDDLE") + 2);
    caret.collapse(true);
    const advance = caret.getBoundingClientRect().left - measure.getBoundingClientRect().left;
    const rect = element.getBoundingClientRect();
    return { x: rect.left + parseFloat(style.paddingLeft) + advance - element.scrollLeft,
      y: rect.top + parseFloat(style.lineHeight) / 2 };
  });
  await giant.locator("#fixture").screenshot({ path: join(output, "long-line-middle.png"), caret: "hide" });
  await giant.mouse.click(middlePoint.x + 1, middlePoint.y);
  const clicked = await field.evaluate((element) => ({ offset: element.selectionStart - element.value.indexOf("MIDDLE"),
    left: element.scrollLeft, outer: element.closest(".rust-editor").scrollLeft, focus: document.activeElement === element }));
  assert.equal(clicked.offset, 2, `native click at ${JSON.stringify(middlePoint)} gave ${JSON.stringify(clicked)}`);
  await giant.keyboard.insertText("x");
  await expectGiant(giantLine.slice(0, middle + 2) + "x" + giantLine.slice(middle + 2) + "\r\n" + following, "edit at panned offset");
  await field.press("Meta+z");
  await expectGiant(giantLine + "\r\n" + following, "undo the panned edit");
  const beforeWheel = await giantViewport.evaluate((element) => element.scrollLeft);
  await giant.mouse.move(middlePoint.x, middlePoint.y);
  await giant.mouse.wheel(120, 0);
  await giant.waitForFunction((before) => document.querySelector(".rust-editor").scrollLeft > before, beforeWheel);
  await field.press("End");
  assert.ok(await field.evaluate((element) => element.value.length <= 32768
    && element.value.slice(element.selectionStart - "🐝tail".length, element.selectionStart) === "🐝tail"
    && element.scrollLeft > 0));
  await giant.keyboard.insertText("!");
  await giant.locator("#fixture").screenshot({ path: join(output, "long-line-tail.png"), caret: "hide" });
  await expectGiant(giantLine + "!\r\n" + following, "edit at End");
  await field.press("Home");
  assert.ok(await field.evaluate((element) => element.selectionStart === 0 && element.scrollLeft === 0));
  await giant.keyboard.insertText("?");
  await expectGiant("?" + giantLine + "!\r\n" + following, "edit at Home");
  await giant.locator(".rust-editor").evaluate((element) => { element.scrollTop = 18; });
  await giant.waitForFunction(() => document.querySelector("textarea").value.startsWith("after the long line\n"));
  await giant.keyboard.insertText("+");
  await expectGiant("?+" + giantLine + "!\r\n" + following, "resume parked caret");
  await field.press("Home");
  await field.press("Enter");
  await expectGiant("\r\n?+" + giantLine + "!\r\n" + following, "preserve clipped CRLF");
  console.log(`Panned through a ${giantLine.length}-unit line, edited its middle and both ends, and reached the rows beneath it.`);
  await giant.close();

  const leading = "short row\nshort row\n";
  const lastLine = await open("rust", leading + giantLine);
  const lastField = lastLine.getByRole("textbox", { name: "Source editor" });
  await lastField.focus();
  assert.ok(await lastField.evaluate((element) => element.value.startsWith("short row\nshort row\n")
    && element.closest(".rust-editor").scrollWidth > element.clientWidth), "keep the leading rows at the start of a scrollable long row");
  await lastField.evaluate((element, start) => element.setSelectionRange(start, start), leading.length);
  await lastField.press("End");
  await lastLine.keyboard.insertText("!");
  assert.ok(await lastLine.evaluate(() => window.editorFixture.read(true)) === leading + giantLine + "!", "edit at the last line's End");
  await lastLine.close();

  const scaledText = "b".repeat(1_800_000) + "SCALED" + "b".repeat(600_000 - 6);
  const scaled = await open("rust", scaledText);
  const scaledViewport = scaled.locator(".rust-editor");
  const extent = await scaledViewport.evaluate((element) => {
    const width = element.scrollWidth;
    element.scrollLeft = (width - element.clientWidth) * 0.75;
    return width;
  });
  assert.equal(extent, 8_000_000, "keep the DOM scroll width within the configured cap");
  await scaled.waitForFunction(() => {
    const field = document.querySelector("textarea");
    return field.value.length <= 4096 && field.value.includes("SCALED");
  });
  await scaled.close();
  console.log("Reached the last quarter of a 2,400,000-unit row with a capped native scrollbar.");

  const allSource = "start\r\n" + "row😀\r\n".repeat(9000) + "document tail";
  const all = await open("rust", allSource);
  const allField = all.getByRole("textbox", { name: "Source editor" });
  const allViewport = all.locator(".rust-editor");
  const readAll = () => all.evaluate(() => window.editorFixture.read(true));
  const clipboard = (type, text = "") => allField.evaluate((element, { type, text }) => {
    const clipboardData = new DataTransfer();
    clipboardData.setData("text/plain", text);
    const event = new ClipboardEvent(type, { bubbles: true, cancelable: true });
    // Supply the private payload directly. Firefox may replace constructor data for synthetic events.
    Object.defineProperty(event, "clipboardData", { value: clipboardData });
    const initial = event.clipboardData?.getData("text/plain");
    element.dispatchEvent(event);
    return { handled: event.defaultPrevented, text: event.clipboardData?.getData("text/plain"), initial };
  }, { type, text });
  await allField.press("Meta+a");
  await allViewport.evaluate((element) => { element.scrollTop = element.scrollHeight; });
  await all.waitForFunction(() => document.querySelector("textarea").value.endsWith("document tail"));
  assert.ok(await allField.evaluate((element) => element.selectionStart === 0
    && element.selectionEnd === element.value.length && element.value.length < 32768));
  const copied = await clipboard("copy");
  assert.ok(copied.handled && copied.text === allSource, "copy publishes the full exact source");
  await allField.evaluate((element) => { element.readOnly = true; });
  const refused = await clipboard("cut", "unchanged");
  assert.ok(refused.handled && refused.text === refused.initial, "read-only cut leaves the clipboard untouched");
  assert.ok(await readAll() === allSource, "read-only cut retains source");
  await allField.evaluate((element) => { element.readOnly = false; });
  const cut = await clipboard("cut");
  assert.ok(cut.handled && cut.text === allSource, "cut publishes the full exact source");
  assert.equal(await readAll(), "");
  await allField.press("Meta+z");
  assert.ok(await readAll() === allSource, "undo restores the full source after cut");
  const inputEvents = [];
  await all.exposeFunction("recordSelectionInput", (event) => { inputEvents.push(event); });
  await allField.evaluate((element) => {
    for (const name of ["beforeinput", "input", "compositionstart", "compositionend"]) {
      element.addEventListener(name, (event) => window.recordSelectionInput([
        event.type, event.inputType, event.data?.slice(0, 24), event.isComposing, event.cancelable,
      ]), { capture: true });
    }
  });
  await all.keyboard.insertText("type over all");
  const typed = await readAll();
  assert.ok(typed === "type over all", `typing replaces the entire selection; got ${JSON.stringify(typed.slice(0, 20))}, events ${JSON.stringify(inputEvents)}`);
  await allField.press("Meta+z");
  const pasted = await clipboard("paste", "📝\r\nnew\n");
  assert.ok(pasted.handled && pasted.text === "📝\r\nnew\n", "paste uses the clipboard payload");
  assert.ok(await readAll() === "📝\r\nnew\n", "paste replaces the entire selection with exact text");
  await allField.press("Meta+z");
  await allField.press("Backspace");
  assert.equal(await readAll(), "");
  await allField.press("Meta+z");
  assert.ok(await readAll() === allSource, "undo restores the full source after deletion");
  console.log("Selected across browser windows and verified exact clipboard, replacement, and undo.");
  await all.close();

  const rows = Array.from({ length: 150 }, (_, index) => index === 14 ? "x\r\n" : `row ${index} 🐝\r\n`);
  const sourceRows = rows.join("");
  const extended = await open("rust", sourceRows);
  const extendedField = extended.getByRole("textbox", { name: "Source editor" });
  const at = (line) => rows.slice(0, line).join("").length + 2;
  await extendedField.focus();
  await extendedField.evaluate((element) => {
    const start = Array.from(element.value.matchAll(/\n/g))[2].index + 3;
    element.setSelectionRange(start, start);
  });
  const extend = async (arrow, count) => {
    await extended.keyboard.down("Shift");
    for (let i = 0; i < count; i++) await extended.keyboard.press(arrow);
    await extended.keyboard.up("Shift");
  };
  const copySelection = (field = extendedField) => copySourceSelection(field);
  const mixedColumns = ["abcdefghij\r\n", ...Array.from({ length: 96 }, (_, index) =>
    ["a\tbcd", "🐝🐝abcdefghijkl", "a", "abcdefghij", "a\u0301bcdefghij"][index % 5] + "\r\n")].join("");
  async function visualColumns(mode) {
    const page = await open(mode, mixedColumns);
    const field = page.getByRole("textbox", { name: "Source editor" });
    await field.focus();
    await field.evaluate((element) => element.setSelectionRange(5, 5));
    const states = [];
    for (const [arrow, count] of [["ArrowDown", 11], ["ArrowDown", 1], ["ArrowDown", 1], ["ArrowDown", 52],
      ["ArrowDown", 1], ["ArrowDown", 1], ["ArrowUp", 3]]) {
      await page.keyboard.down("Shift");
      for (let i = 0; i < count; i++) await page.keyboard.press(arrow);
      await page.keyboard.up("Shift");
      const selected = mode === "rust" ? (await copySelection(field)).replace(/\r\n/g, "\n")
        : await field.evaluate((element) => element.value.slice(element.selectionStart, element.selectionEnd));
      states.push({ length: selected.length, tail: selected.slice(-24) });
    }
    await page.close();
    return states;
  }
  const nativeColumns = await visualColumns("native");
  const rustColumns = await visualColumns("rust");
  assert.deepEqual(rustColumns, nativeColumns);
  await writeFile(join(output, "visual-columns.json"), JSON.stringify({ engine, nativeColumns, rustColumns }, null, 2));
  console.log("Matched native Shift-arrow selections across tabs, emoji, and short rows.");

  // Compare a real native textarea with a Rust textarea that must cross a
  // window boundary. Inspect the whole selected source through its clipboard.
  async function documentBoundaries(mode) {
    const page = await open(mode, sourceRows);
    const field = page.getByRole("textbox", { name: "Source editor" });
    try {
      const [modifiers, up, down] = await wholeDocumentKeys(page);
      await field.focus();
      await field.evaluate(element => element.setSelectionRange(6, 6));
      const selectedSource = async () => mode === "rust" ? await copySelection(field)
        : await field.evaluate(element => element.value.slice(element.selectionStart, element.selectionEnd));
      const context = () => field.evaluate(element => ({
        before: element.value.slice(Math.max(0, element.selectionStart - 12), element.selectionStart),
        after: element.value.slice(element.selectionEnd, element.selectionEnd + 12),
        collapsed: element.selectionStart === element.selectionEnd,
      }));
      const states = [];
      for (const key of [down, up]) {
        await field.press(`${modifiers}+Shift+${key}`);
        const text = await selectedSource();
        const direction = await field.evaluate(element => element.selectionDirection);
        states.push({ text, direction });
      }
      await field.press(`${modifiers}+${down}`);
      states.push(await context());
      await page.keyboard.insertText("!");
      assert.equal((await page.evaluate(() => window.editorFixture.read(true))).replace(/\r\n/g, "\n"),
        sourceRows.replace(/\r\n/g, "\n") + "!");
      await field.press(`${modifiers}+${up}`);
      states.push(await context());
      return states;
    } finally {
      await page.close();
    }
  }
  const [nativeEnd, nativeStart, ...nativeCarets] = await documentBoundaries("native");
  const [rustEnd, rustStart, ...rustCarets] = await documentBoundaries("rust");
  for (const [native, rust] of [[nativeEnd, rustEnd], [nativeStart, rustStart]]) {
    assert.ok(rust.text === native.text.replace(/\n/g, "\r\n"),
      `Document-boundary shortcut selected ${rust.text.length} units instead of the native range of ${native.text.length} normalized units`);
    assert.equal(rust.direction, native.direction);
  }
  assert.deepEqual(rustCarets, nativeCarets);
  console.log("Matched native document-boundary navigation and selection across virtual windows.");

  await extend("ArrowDown", 82);
  assert.equal(await copySelection(), sourceRows.slice(at(3), at(85)));
  assert.ok(await extendedField.evaluate((element) => element.value.length < 32768 && !element.value.includes("row 3 🐝")));
  await extend("ArrowUp", 84);
  assert.equal(await copySelection(), sourceRows.slice(at(1), at(3)));
  assert.equal(await extendedField.evaluate((element) => element.selectionDirection), "backward");
  await extendedField.press("Backspace");
  assert.equal(await extended.evaluate(() => window.editorFixture.read(true)), sourceRows.slice(0, at(1)) + sourceRows.slice(at(3)));
  await extendedField.press("Meta+z");
  assert.equal(await copySelection(), sourceRows.slice(at(1), at(3)));
  console.log("Extended a selection across textarea windows and reversed past its original source anchor.");

  await extended.setViewportSize({ width: 560, height: 300 });
  await extended.locator("#fixture").evaluate((element) => { element.style.marginTop = "32px"; });
  const dragViewport = extended.locator(".rust-editor");
  await dragViewport.evaluate((element) => { element.scrollTop = 12 * 18; });
  await extended.waitForFunction(() => document.querySelector(".rust-editor").scrollTop === 12 * 18);
  const frame = await dragViewport.boundingBox();
  const x = frame.x + 3;
  await extended.mouse.move(x, frame.y + (20 - 12 + 0.5) * 18);
  await extended.mouse.down();
  await extended.mouse.move(x, frame.y + frame.height + 24);
  await extended.waitForFunction(() => !document.querySelector("textarea").value.includes("row 20 🐝"));
  const dragged = await copySelection();
  assert.ok(dragged.startsWith(rows[20]) && dragged.length > 300, "downward drag retains the original source anchor");
  await extended.mouse.move(x, frame.y - 16);
  await extended.waitForFunction(() => document.querySelector(".rust-editor").scrollTop === 0);
  await extended.mouse.up();
  assert.equal(await copySelection(), rows.slice(0, 20).join(""));
  assert.equal(await extendedField.evaluate((element) => element.selectionDirection), "backward");
  await extended.locator("#fixture").screenshot({ path: join(output, "drag-selection.png"), caret: "hide" });
  console.log("Dragged past both viewport edges and retained the reversed exact source range.");
  // Let browser shutdown close the page after the captured pointer gesture.


}

async function open(mode, source, width = 560, setup) {
  const page = await browser.newPage({ viewport: { width, height: 216 }, deviceScaleFactor: 1 });
  await setup?.(page);
  await page.route("**/fixture-source", (route) => route.fulfill({ body: source, contentType: "text/plain; charset=utf-8" }));
  await page.route("**/fixture-editor.wasm", (route) => route.fulfill({ body: wasm, contentType: "application/wasm" }));
  await page.goto(`${url}?mode=${mode}`);
  await page.locator("#fixture[data-ready=true]").waitFor();
  return page;
}

async function verifyRoom() {
  const origin = process.env.HICKORY_RUST_ROOM_ORIGIN;
  const room = process.env.HICKORY_RUST_ROOM_ID;
  const packaged = process.env.HICKORY_RUST_ROOM_ASSETS;
  const bindings = process.env.HICKORY_RUST_ROOM_BINDINGS;
  const roomWasm = process.env.HICKORY_RUST_ROOM_WASM;
  assert(origin && room && (packaged || bindings && roomWasm), "Supply an owned room origin, room ID and packaged assets or generated bindings.");
  const local = packaged ? undefined : await Promise.all([readFile(bindings), readFile(roomWasm)]);
  const seed = "one 😀\r\nsecond line\r\n";
  const params = new URLSearchParams({ mode: "room", engine: origin, room });
  if (packaged) params.set("roomAssets", packaged);
  const live = `${url}?${params}`;
  const opened = [];
  let hold = true;
  async function peer(address = live, { saved, holdSync = false, blackhole = false, state = "synced" } = {}) {
    const page = await browser.newPage();
    if (!nativeCompare) await page.clock.install();
    opened.push(page);
    page.on("pageerror", (error) => console.error("Room editor:", error));
    page.on("console", (message) => { if (message.type() === "error") console.error("Room browser:", message.text()); });
    const updates = [];
    const link = { blackhole, connections: 0, frames: [] };
    const inbound = [];
    link.releaseSync = () => {
      holdSync = false;
      for (const send of inbound.splice(0)) send();
    };
    if (saved !== undefined) await page.route("**/fixture-source", route =>
      route.fulfill({ body: saved, contentType: "text/plain; charset=utf-8" }));
    if (local) {
      const [module, bytes] = local;
      await page.route((address) => address.pathname === "/fixture-room.js", (route) => route.fulfill({ body: module, contentType: "text/javascript" }));
      await page.route("**/hick_editor_bg.wasm", (route) => route.fulfill({ body: bytes, contentType: "application/wasm" }));
    }
    if (!nativeCompare) await page.routeWebSocket((address) => address.pathname === "/api/ws", (client) => {
      link.connections++;
      const server = client.connectToServer();
      const summary = (message) => typeof message === "string" ? "text" : [message.length, ...message.subarray(0, 3)];
      server.onMessage((message) => {
        link.frames.push(["in", summary(message)]);
        if (link.blackhole) return;
        if (holdSync && typeof message !== "string" && message[0] === 0) inbound.push(() => client.send(message));
        else client.send(message);
      });
      client.onMessage((message) => {
        link.frames.push(["out", summary(message)]);
        if (link.blackhole) return;
        if (hold && typeof message !== "string" && message[0] === 0 && message[1] === 0 && message[2] === 2) {
          updates.push(() => server.send(message));
        } else server.send(message);
      });
    });
    await page.goto(address);
    await page.locator(`#fixture[data-room=${state}]`).waitFor();
    return { page, updates, link, input: page.getByRole("textbox", { name: "Source editor" }) };
  }
  async function edit(peer, atEnd, text) {
    await peer.input.focus();
    await peer.input.evaluate((input, end) => {
      const offset = end ? input.value.length - 1 : 0;
      input.setSelectionRange(offset, offset);
    }, atEnd);
    await peer.page.keyboard.insertText(text);
  }
  const read = (peer) => peer.page.evaluate(() => window.editorFixture.read(true));
  async function expectSource(peer, text) {
    try {
      await peer.page.waitForFunction((source) => window.editorFixture.read(true) === source, text, { timeout: 8000 });
    } catch (error) {
      const state = await peer.page.locator("#fixture").getAttribute("data-room");
      throw new Error(JSON.stringify({ state, actual: await read(peer), expected: text, connections: peer.link.connections, frames: peer.link.frames }), { cause: error });
    }
  }
  try {
    if (nativeCompare) {
      const browserPeer = await peer();
      assert.equal(await read(browserPeer), seed);
      const client = await browserPeer.page.evaluate(() => window.editorFixture.clientID);
      assert(Number.isInteger(client));
      const endpoint = new URL("/api/ws", origin);
      endpoint.protocol = endpoint.protocol === "https:" ? "wss:" : "ws:";
      endpoint.searchParams.set("doc", `doc:${room}`);
      const capture = join(output, "swiftui");
      const native = promisify(execFile)(nativeCompare,
        ["--verify-browser-peer", endpoint.href, String(client), capture], { timeout: 30_000 });
      const marker = (offset) => browserPeer.page.locator(`.rust-editor-peer-caret[data-offset="${offset}"]`);
      const merged = "xone 😀\r\nsecond lineby\r\n";
      await Promise.all([native, (async () => {
        await marker(4).waitFor({ timeout: 8000 });
        await edit(browserPeer, true, "b");
        await expectSource(browserPeer, "xone 😀\r\nsecond lineb\r\n");
        await marker(1).waitFor({ timeout: 8000 });
        await browserPeer.page.locator("#fixture").screenshot({ path: join(output, "swiftui-peer-caret.png"), caret: "hide" });
        await edit(browserPeer, true, "y");
        assert.equal(await read(browserPeer), merged);
      })()]);
      assert.equal(await readFile(join(capture, "converged-source.txt"), "utf8"), merged);
      console.log(`${engine} and SwiftUI exchanged edits and relative carets in one live room.`);
      return;
    }
    const stalled = await peer(live, { blackhole: true, state: "connecting" });
    assert.equal(await stalled.input.evaluate((input) => input.readOnly), true);
    await stalled.page.clock.fastForward(8_000);
    await stalled.page.locator("#fixture[data-room=offline]").waitFor();
    assert.equal(stalled.link.connections, 1);
    stalled.link.blackhole = false;
    await stalled.page.clock.fastForward(1_000);
    await expectSource(stalled, seed);
    assert.equal(stalled.link.connections, 2);
    await stalled.page.close();

    const [first, second] = await Promise.all([peer(), peer()]);
    assert.equal(await read(first), seed);
    assert.equal(await read(second), seed);
    assert.equal(await second.input.evaluate((input) => input.selectionStart), 0);
    await Promise.all([edit(first, false, "A"), edit(second, true, "B")]);
    assert.equal(await read(first), "Aone 😀\r\nsecond line\r\n");
    assert.equal(await read(second), "one 😀\r\nsecond lineB\r\n");
    assert.equal(first.updates.length, 1);
    assert.equal(second.updates.length, 1);
    hold = false;
    for (const send of [...first.updates, ...second.updates]) send();
    const concurrent = "Aone 😀\r\nsecond lineB\r\n";
    await Promise.all([expectSource(first, concurrent), expectSource(second, concurrent)]);
    assert.equal(await second.input.evaluate((input) => input.selectionStart), concurrent.replace(/\r\n/g, "\n").length - 1);
    const carets = first.page.locator(".rust-editor-peer-caret");
    const peerOffset = concurrent.length - 2;
    await first.page.locator(`.rust-editor-peer-caret[data-offset="${peerOffset}"]`).waitFor();
    assert.equal(await carets.count(), 1);
    await first.page.locator("#fixture").screenshot({ path: join(output, "peer-caret.png"), caret: "hide" });
    await second.input.evaluate((input) => { input.dataset.beforeStall = "true"; });
    second.link.blackhole = true;
    await second.page.clock.fastForward(12_000);
    assert.equal(await second.page.locator("#fixture").getAttribute("data-room"), "synced");
    assert(second.link.frames.filter(([direction, frame]) => direction === "out" && frame[1] === 0 && frame[2] === 0 && frame[3] === 0).length >= 2);
    await second.page.clock.fastForward(5_000);
    await second.page.locator("#fixture[data-room=offline]").waitFor();
    await Promise.all([edit(first, false, "!"), edit(second, true, "?")]);
    assert.equal(await read(first), "!Aone 😀\r\nsecond lineB\r\n");
    assert.equal(await read(second), "Aone 😀\r\nsecond lineB?\r\n");
    await first.page.locator(`.rust-editor-peer-caret[data-offset="${peerOffset + 1}"]`).waitFor();
    await first.page.clock.fastForward(33_000);
    await carets.waitFor({ state: "detached" });
    second.link.blackhole = false;
    const recovered = "!Aone 😀\r\nsecond lineB?\r\n";
    await Promise.all([expectSource(first, recovered), expectSource(second, recovered)]);
    assert.equal(await second.input.getAttribute("data-before-stall"), "true");
    const newcomer = await peer();
    assert.equal(await read(newcomer), recovered);
    await first.page.locator(`.rust-editor-peer-caret[data-offset="${recovered.length - 2}"]`).waitFor();
    const [modifier] = await wholeDocumentKeys(first.page);
    const replay = expected => Promise.all([first, second, newcomer].map(peer => expectSource(peer, expected)));
    await first.input.press(`${modifier}+z`);
    await replay(recovered.slice(1));
    await first.input.press(`${modifier}+Shift+z`);
    await replay(recovered);
    await edit(first, false, "~");
    await expectSource(second, "~" + recovered);
    await first.input.press(`${modifier}+z`);
    await replay(recovered);
    const updatePackets = () => first.link.frames.filter(([direction, frame]) => direction === "out"
      && Array.isArray(frame) && frame[1] === 0 && frame[2] === 0 && frame[3] === 2).length;
    const beforeTyping = updatePackets();
    await first.input.evaluate(input => input.setSelectionRange(0, 0));
    await first.input.pressSequentially("abc");
    await replay("abc" + recovered);
    assert.equal(updatePackets() - beforeTyping, 3, "A typing group did not stream three distinct room updates");
    await first.input.press(`${modifier}+z`);
    await replay(recovered);
    await first.input.press(`${modifier}+Shift+z`);
    await replay("abc" + recovered);
    await first.input.press(`${modifier}+z`);
    await replay(recovered);
    await writeFile(join(output, "collaboration.json"), JSON.stringify({ engine, version: browser.version(), seed, concurrent, recovered, reopened: true,
      streamedTypingUpdates: 3, groupedTypingHistory: true,
      peerCaret: { offset: peerOffset, afterEdit: peerOffset + 1, expired: true, reconnected: recovered.length - 2 } }, null, 2));
    console.log(`${engine}: recovered socket stalls, merged offline edits, verified relative carets, and replayed local history and streamed typing groups with peer edits intact.`);

    const previewRoom = process.env.HICKORY_RUST_PREVIEW_ROOM_ID;
    if (previewRoom) {
      const target = new URL(live);
      target.searchParams.set("room", previewRoom);
      target.searchParams.set("savedPreview", "");
      const saved = Array.from({ length: 200 }, (_, line) => `Preview row ${line} 😀\r\n`).join("");
      const preview = await peer(target.href, { saved, holdSync: true, state: "connecting" });
      const { input, page, link } = preview;
      const viewport = page.locator(".rust-editor");
      const state = () => input.evaluate(element => {
        const top = element.closest(".rust-editor").scrollTop;
        return { top, first: element.value.split("\n", 1)[0], start: element.selectionStart, end: element.selectionEnd,
          direction: element.selectionDirection, focused: document.activeElement === element };
      });
      await expectSource(preview, saved);
      assert.equal(await input.evaluate(element => element.readOnly), true);
      await input.focus();
      await page.keyboard.insertText("blocked");
      await expectSource(preview, saved);
      await viewport.evaluate(element => { element.scrollTop = 100 * 18; });
      await page.waitForFunction(() => document.querySelector("textarea").value.includes("Preview row 100 😀"));
      await viewport.click({ position: { x: 32, y: 9 } });
      await input.evaluate(element => {
        window.originalPreviewInput = element;
        const start = element.value.indexOf("Preview row 100 😀");
        element.setSelectionRange(start + 2, start + 9, "backward");
      });
      const before = await state();
      assert.ok(before.top >= 100 * 18 && before.end > before.start);
      link.releaseSync();
      await page.locator("#fixture[data-room=synced]").waitFor();
      await page.waitForFunction(() => window.originalPreviewInput.readOnly === false);
      assert.equal(await input.evaluate(element => element === window.originalPreviewInput), true);
      assert.deepEqual(await state(), before);
      assert.ok(!link.frames.some(([direction, frame]) => direction === "out" && frame[1] === 0 && frame[2] === 0 && frame[3] === 2));

      const mismatch = saved.replaceAll("\r\n", "\n");
      const stale = await peer(target.href, { saved: mismatch, state: "preview-conflict" });
      assert.equal(await stale.input.evaluate(element => element.readOnly), true);
      await expectSource(stale, mismatch);

      target.searchParams.delete("savedPreview");
      const connected = await peer(target.href);
      await expectSource(connected, saved);
      const row = saved.indexOf("Preview row 100 😀");
      const edited = saved.slice(0, row + 2) + "X" + saved.slice(row + 9);
      await input.focus();
      await page.keyboard.insertText("X");
      await Promise.all([expectSource(preview, edited), expectSource(connected, edited), expectSource(stale, mismatch)]);
      console.log(`${engine}: kept the saved preview, native selection and scroll through room admission; refused a different saved snapshot.`);
    }

    // CodeMirror consumes LF text in the production web editor. Give the mixed
    // room a separate LF source so each editor uses the same UTF-16 coordinates.
    const interop = process.env.HICKORY_RUST_INTEROP_ROOM_ID;
    if (interop) {
      const target = new URL(live);
      target.searchParams.set("room", interop);
      const rust = await peer(target.href);
      target.searchParams.set("mode", "yjs");
      const web = await peer(target.href);
      const source = seed.replaceAll("\r\n", "\n");
      await Promise.all([expectSource(rust, source), expectSource(web, source)]);
      const rustCaret = (offset) => rust.page.locator(`.rust-editor-peer-caret[data-offset="${offset}"]`);
      const webCaret = (offset) => web.page.waitForFunction(point => window.editorFixture.peerCaret() === point, offset);
      await web.input.focus();
      for (let i = 0; i < 5; i++) await web.input.press("ArrowRight");
      await rustCaret(6).waitFor();
      await web.page.keyboard.insertText("J");
      await expectSource(rust, "one 😀J\nsecond line\n");
      await edit(rust, false, "R");
      const mixed = "Rone 😀J\nsecond line\n";
      await expectSource(web, mixed);
      await webCaret(1);
      await rustCaret(8).waitFor();
      await rust.input.evaluate(input => input.setSelectionRange(input.value.length - 1, input.value.length - 1));
      await rust.input.press("ArrowRight");
      await webCaret(mixed.length);
      console.log(`${engine}: CodeMirror and Rust exchanged edits and relative carets across emoji and the end of the shared source.`);
    }
  } finally {
    await Promise.all(opened.map((page) => page.close()));
  }
}
</webhost:copy>

## Index large code documents away from the viewport

Copy one immutable Rust snapshot to the worker in bounded turns. The worker
builds the lexical index once and returns small windows near the reader.
Closing or editing the source terminates the worker for that revision.
The standalone buffer shares its compiled module. A room starts the same
packaged bindings in the worker so its WebAssembly imports are available.
Both read only the immutable source snapshot, and a peer edit retires that
snapshot through the same revision check as a local edit.

<webhost:copy id="editor-browser-code-wrap-worker">
import type { CodeWrapWorkerReply, CodeWrapWorkerRequest } from "./buffer";

type WrapExports = WebAssembly.Exports & {
  memory: WebAssembly.Memory;
  hick_editor_wasm_alloc(bytes: number): number;
  hick_editor_wasm_free(pointer: number, bytes: number): void;
  hick_editor_code_wrap_index_open(pointer: number, bytes: number): number;
  hick_editor_wasm_export_code_window(index: number, start: number, end: number, output: number, words: number): number;
};

const worker = self as unknown as {
  onmessage: (event: MessageEvent<CodeWrapWorkerRequest>) => void;
  postMessage(reply: CodeWrapWorkerReply, transfer?: Transferable[]): void;
};
let api: WrapExports, input: number, byteLength: number, copied = 0, index = 0;
let pending = Promise.resolve();
worker.onmessage = ({ data }) => {
  pending = pending.then(() => receive(data)).catch(() => worker.postMessage({ kind: "error" }));
};

async function receive(message: CodeWrapWorkerRequest) {
  switch (message.kind) {
    case "open": {
      const runtime = message.runtime;
      if (typeof runtime === "string") {
        const bindings = await import(/* @vite-ignore */ runtime);
        api = await bindings.default() as WrapExports;
      } else {
        const instance = await WebAssembly.instantiate(runtime);
        api = instance.exports as WrapExports;
      }
      byteLength = message.byteLength;
      input = api.hick_editor_wasm_alloc(byteLength) >>> 0;
      if (!input) throw new Error("Could not allocate the code source.");
      break;
    }
    case "append": {
      const bytes = message.bytes;
      if (!input || bytes.length > byteLength - copied) throw new Error("Invalid code source transfer.");
      new Uint8Array(api.memory.buffer, input + copied, bytes.length).set(bytes);
      copied += bytes.length;
      break;
    }
    case "finish":
      if (!input || copied !== byteLength) throw new Error("Incomplete code source transfer.");
      index = api.hick_editor_code_wrap_index_open(input, byteLength) >>> 0;
      api.hick_editor_wasm_free(input, byteLength);
      input = 0;
      if (!index) throw new Error("Could not index the code source.");
      worker.postMessage({ kind: "ready" });
      break;
    case "window": {
      const range = message.range;
      const words = 1 + 3 * (range.end - range.start);
      const output = api.hick_editor_wasm_alloc(words * 4) >>> 0;
      if (!output) throw new Error("Could not allocate a code window.");
      try {
        const count = api.hick_editor_wasm_export_code_window(index, range.start, range.end, output, words);
        if (count < 0) worker.postMessage({ kind: "window", range });
        else {
          const packet = new Uint32Array(api.memory.buffer, output, count).slice();
          worker.postMessage({ kind: "window", range, packet }, [packet.buffer]);
        }
      } finally {
        api.hick_editor_wasm_free(output, words * 4);
      }
      break;
    }
  }
}
</webhost:copy>

<webhost:file path="crates/hick-editor/src/wasm.rs"><webhost:paste select="#editor-browser-wasm-allocation"/><webhost:paste select="#editor-browser-wrap-abi"/></webhost:file>
<webhost:file path="apps/web/examples/rust-editor/buffer.ts"><webhost:paste select="#editor-browser-wasm-memory"/><webhost:paste select="#editor-browser-snapshot"/><webhost:paste select="#editor-browser-room-transport"/></webhost:file>
<webhost:file path="apps/web/examples/rust-editor/Editor.tsx"><webhost:paste select="#editor-browser-mount"/><webhost:paste select="#editor-browser-coordinates"/><webhost:paste select="#editor-browser-input"/><webhost:paste select="#editor-browser-history-grouping"/><webhost:paste select="#editor-browser-transactions"/></webhost:file>
<webhost:file path="apps/web/examples/rust-editor/code-wrap-worker.ts"><webhost:paste select="#editor-browser-code-wrap-worker"/></webhost:file>
<webhost:file path="apps/web/examples/rust-editor/editor.css"><webhost:paste select="#editor-browser-style"/></webhost:file>
<webhost:file path="apps/web/examples/rust-editor/index.html"><webhost:paste select="#editor-browser-fixture-page"/></webhost:file>
<webhost:file path="apps/web/examples/rust-editor/fixture.tsx"><webhost:paste select="#editor-browser-fixture-modes"/></webhost:file>
<webhost:file path="apps/web/examples/rust-editor/verify.mjs"><webhost:paste select="#editor-browser-fixture-replay"/><webhost:paste select="#editor-browser-history-replay"/><webhost:paste select="#editor-browser-large-range-replays"/><webhost:paste select="#editor-browser-native-replays"/></webhost:file>

Run from the repository root with the installed web dependencies and Chromium.

```sh
CARGO_TARGET_DIR=target/editor-browser cargo rustc --release --locked -p hick-editor --features ffi --target wasm32-unknown-unknown --lib --crate-type cdylib
node apps/web/examples/rust-editor/verify.mjs target/editor-browser/wasm32-unknown-unknown/release/hick_editor.wasm target/editor-browser/capture
```

Set `HICKORY_RUST_INCREMENTAL_OPEN_ONLY=1` to exercise the sliced builder.
The witness makes the time budget expire deterministically, cancels an
opening between slices, and compares the completed source and line index
with a one-call open across UTF-8 and CRLF boundaries.

Set `HICKORY_RUST_WRAP_ONLY=1` to measure the two wrap policies with the
mounted editor's font and verify their exact source ranges near the end of the
repeated .NET demo. The witness also checks CRLF, surrogate boundaries and
continuation indentation. Pass `chromium`, `firefox` or `webkit` as the last
argument and use a fresh capture directory.
Set `HICKORY_RUST_WRAP_FONT_ONLY=1` to change the editor's font size at a
fixed width. The witness checks both wrap policies, exact source, a directed
selection, restoration of the original wrap positions, and the reading
position inside a scrolled paragraph that spans multiple authored lines.

Set `HICKORY_RUST_WRAP_SCROLL_ONLY=1` to read below a still-measuring oversized
line and check the top source row's position when the additional height arrives.
Set `HICKORY_RUST_WRAP_PRIORITY_ONLY=1` to move directly from a measuring
oversized line to a different one, then return to the canceled line.
Set `HICKORY_RUST_WRAP_ADJACENT_ONLY=1` to straddle two oversized lines and
check that both use their measured visual rows in the same native window.
Set `HICKORY_RUST_WRAP_LIMIT_ONLY=1` to fill the native window with projected
rows and check the limit, an edit at the source tail, and exact undo.
Set `HICKORY_RUST_WRAP_OVERSCAN_ONLY=1` to scroll below dense wrapped rows
whose overscan would otherwise crowd the entire viewport out of that window.

Set `HICKORY_RUST_WRAP_REUSE_ONLY=1` to edit above a measured oversized line
and revisit its tail. Watch the deferred measuring surface to confirm the
revisit reuses its breaks. Then replace text inside the line with the same
number of UTF-16 units and confirm that it measures again.

To run the room witness, keep the plain WASM above for the native comparison.
For a Simple Browser bundle built with HICKORY_SIMPLE_RUST_ROOM=1, set
HICKORY_RUST_ROOM_ASSETS to its served simple.html URL. Each fixture peer
loads the build's manifest, JavaScript and WASM over HTTP.

For a standalone fixture using local archives, build the collaborative WASM
separately and generate browser bindings with the wasm-bindgen CLI matching
the version in Cargo.lock.

```sh
CARGO_TARGET_DIR=target/editor-room cargo rustc --release --locked -p hick-editor --features ffi,collaboration --target wasm32-unknown-unknown --lib --crate-type cdylib
wasm-bindgen --target web --out-dir target/editor-room/bindings target/editor-room/wasm32-unknown-unknown/release/hick_editor.wasm
```

With those bindings, set `HICKORY_RUST_ROOM_CODE_CONTEXT_ONLY=1` and point
`HICKORY_RUST_ROOM_BINDINGS` and `HICKORY_RUST_ROOM_WASM` at the generated
JavaScript and Wasm. The browser fixture serves the manifest and creates
two Yrs replicas. A peer edit lands while a large source revision is being
indexed. Check that only the new index reaches the textarea, the caret
stays on its source boundary, and the CRLF file is preserved byte for byte.

Set `HICKORY_RUST_ROOM_HISTORY_ONLY=1` with the same bindings to compare the
engine's stock history against a mounted Yrs editor. A second replica receives
every individual input update and is checked after edits, Undo and Redo. This
isolates native grouping from the live-room transport witness below.

Run the same driver with `HICKORY_RUST_ROOM_ORIGIN` and `HICKORY_RUST_ROOM_ID`
pointing to a disposable Hickory document containing `one 😀` and `second line`
with CRLF endings. Set `HICKORY_RUST_ROOM_BINDINGS` and `HICKORY_RUST_ROOM_WASM`
to the generated `hick_editor.js` and `hick_editor_bg.wasm`. Set
`HICKORY_RUST_ROOM_UI_PORT` if the local engine pins the browser origin. The
witness writes concurrent edits to that room, checks a returning and newly
joining editor, and records the exact merged source.
Set `HICKORY_RUST_ROOM_ONLY=1` to run just the room. The browser route discards
frames with the connection open during initial sync and after admission. It
advances the timers and checks that offline edits merge in the mounted textarea.
After catch-up, Undo and Redo replay the action taken by the first actor
while preserving the second actor's earlier and offline edits on all three
clients.

For the saved-preview replay, set `HICKORY_RUST_PREVIEW_ROOM_ID` to a fresh
document containing 200 lines `Preview row N 😀` for N from 0 through 199,
each terminated by CRLF. The driver holds sync while the reader scrolls and
makes a backward selection. It checks in-place promotion without a source
update, refuses an LF-only preview of the same text, and verifies that a
subsequent edit reaches another actor.

Set `HICKORY_RUST_INTEROP_ROOM_ID` to a second disposable document with the
same seed and LF endings. The mixed replay uses the web app's CodeMirror
collaboration extension and room transport, checks caret offsets after an
emoji and at the end of the document, and edits from both surfaces.

To run just the SwiftUI and React room replay, also set
`HICKORY_RUST_ROOM_NATIVE_COMPARE` to the absolute path of the collaboration
build of `compare` described in [the macOS host](macos-host.md). Use a fresh
room with the same seed. The browser records the remote native caret and
compares the hosts' final source including the original CRLF bytes.

Use a fresh capture directory. The final argument selects Chromium, Firefox,
or WebKit. Set `HICKORY_RUST_NATIVE_REPLAY_ONLY=1` to run just the short
comparison. Each engine receives the same keys, hover and physical pointer
drag in its own native control and in the Rust host. The replay compares
text, directed selection, hover state, cursor style and viewport screenshots
at every step. The standalone fixture mounts the React adapter in isolation.
The [workspace replay](../../../frontends/scripts/simple-browser-driver.mjs.md)
checks opening Markdown previews, guarded table edits, and viewport
preservation in Simple Browser.

Home, End and horizontal panning reach oversized lines through a bounded
source window. History spans window swaps, retaining native typing groups and
atomic source commands. Select All, vertical Shift-arrow selection, and primary mouse
drag span window swaps. Distant horizontal positions are estimated from the
monospaced advance. Bidirectional shaping, exact global widths for tabs and
mixed glyph advances, touch selection across windows, additional history sequences,
browser height limits, and broader native behavior still need implementation
or verification.

</webhost:doc>
