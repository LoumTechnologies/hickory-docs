#[cfg(feature = "collaboration")]
pub mod collaboration;

#[cfg(feature = "ffi")]
mod ffi;
#[cfg(any(feature = "ffi", test))]
mod linked_fields;
#[cfg(feature = "ffi")]
mod layout_ffi;
#[cfg(all(feature = "ffi", target_arch = "wasm32"))]
mod wasm;

pub mod layout;
pub mod wrapping;

use ropey::Rope;
use std::{io, ops::Range, sync::{Arc, Mutex, Weak}};

struct SourceRevision {
    text: Rope,
    projection: Mutex<Weak<Vec<usize>>>,
}

impl SourceRevision {
    fn new(text: Rope, projection: Option<&Arc<Vec<usize>>>) -> Self {
        Self {
            text,
            projection: Mutex::new(projection.map_or_else(Weak::new, Arc::downgrade)),
        }
    }

    fn cached_projection(&self) -> Option<Arc<Vec<usize>>> {
        self.projection.try_lock().ok()?.upgrade()
    }

    fn cache_projection(&self, projection: &Arc<Vec<usize>>) {
        if let Ok(mut cached) = self.projection.try_lock() {
            *cached = Arc::downgrade(projection);
        }
    }

    fn can_reuse_projection(text: &Rope, range: &Range<usize>, replacement: &str, index: &[usize]) -> bool {
        // Before an existing pair, all later scalar positions must stay fixed.
        if index.last().is_some_and(|last| range.start <= *last) {
            if replacement.chars().count() != range.end - range.start {
                return false;
            }
            let next = index.partition_point(|inside| *inside < range.start);
            if index.get(next).is_some_and(|inside| *inside <= range.end) {
                return false;
            }
        }
        if replacement.contains("\r\n") {
            return false;
        }
        let left = range.start.checked_sub(1).and_then(|at| text.get_char(at));
        let right = text.get_char(range.end);
        let first = replacement.chars().next().or(right);
        let last = replacement.chars().next_back().or(left);
        !(left == Some('\r') && first == Some('\n') || last == Some('\r') && right == Some('\n'))
    }
}

impl std::ops::Deref for SourceRevision {
    type Target = Rope;
    fn deref(&self) -> &Rope { &self.text }
}

/// An immutable text revision. Cloning a snapshot shares all its text.
#[derive(Clone)]
pub struct Snapshot {
    rope: Arc<SourceRevision>,
    recent_edit: Option<usize>,
    change: Option<DirectChange>,
    text_identity: Arc<TextIdentity>,
}

struct TextIdentity {
    origin: Option<TextOrigin>,
}

struct TextOrigin {
    before: Weak<TextIdentity>,
    ranges: Change,
}

#[derive(Clone)]
struct DirectChange {
    predecessor: Weak<SourceRevision>,
    ranges: Change,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum EditError {
    StaleSnapshot,
    InvalidRange,
}

/// The affected ranges in the previous and current snapshots, in UTF-8 bytes.
#[derive(Clone, Debug, Eq, PartialEq)]
pub struct Change {
    pub before: Range<usize>,
    pub after: Range<usize>,
}

impl Snapshot {
    /// Compare immutable revision identity without reading any source bytes.
    pub fn same_revision(&self, other: &Self) -> bool {
        Arc::ptr_eq(&self.rope, &other.rope)
    }

    /// Exact replacement/known-restore ranges from this revision's immediate predecessor.
    ///
    /// Constant work: never compares source bytes or walks history. A missing
    /// receipt (including unproven restore, batch, unrelated or skipped revisions) is not
    /// evidence of unchanged text. Ranges are authored UTF-8 byte boundaries.
    pub fn change_from(&self, before: &Self) -> Option<&Change> {
        let change = self.change.as_ref()?;
        Weak::ptr_eq(&change.predecessor, &Arc::downgrade(&before.rope))
            .then_some(&change.ranges)
    }

    fn restore_change(&self, saved: &Self) -> Option<Change> {
        if Arc::ptr_eq(&self.text_identity, &saved.text_identity) {
            return Some(Change { before: 0..0, after: 0..0 });
        }
        if let Some(origin) = &self.text_identity.origin {
            if Weak::ptr_eq(&origin.before, &Arc::downgrade(&saved.text_identity)) {
                return Some(Change { before: origin.ranges.after.clone(), after: origin.ranges.before.clone() });
            }
        }
        let origin = saved.text_identity.origin.as_ref()?;
        Weak::ptr_eq(&origin.before, &Arc::downgrade(&self.text_identity))
            .then(|| origin.ranges.clone())
    }

    /// Equal bytes can belong to different revisions, for example after Undo.
    pub fn same_text(&self, other: &Self) -> bool {
        if self.rope.is_instance(&other.rope) {
            return true;
        }
        if self.len_bytes() != other.len_bytes() {
            return false;
        }
        if let Some(probe) = self.edit_probe(self.recent_edit.or(other.recent_edit)) {
            let (left, at, _, _) = self.rope.chunk_at_byte(probe);
            let left = left.as_bytes();
            let (right, other_at, _, _) = other.rope.chunk_at_byte(probe);
            let start = at.max(other_at);
            let end = (at + left.len()).min(other_at + right.len());
            if left[start - at..end - at] != right.as_bytes()[start - other_at..end - other_at] {
                return false;
            }
        }
        let mut other_chunks = other.rope.chunks();
        let mut right: &[u8] = &[];
        for chunk in self.rope.chunks() {
            let mut left = chunk.as_bytes();
            while !left.is_empty() {
                if right.is_empty() {
                    let Some(chunk) = other_chunks.next() else {
                        return false;
                    };
                    right = chunk.as_bytes();
                }
                let overlap = left.len().min(right.len());
                let (left_bytes, left_rest) = left.split_at(overlap);
                let (right_bytes, right_rest) = right.split_at(overlap);
                if !std::ptr::eq(left_bytes, right_bytes) && left_bytes != right_bytes {
                    return false;
                }
                left = left_rest;
                right = right_rest;
            }
        }
        true
    }

    /// Compare a saved baseline with the draft without joining the rope.
    pub fn matches_bytes(&self, bytes: &[u8]) -> bool {
        if bytes.len() != self.len_bytes() {
            return false;
        }
        if let Some(probe) = self.edit_probe(self.recent_edit) {
            let (chunk, at, _, _) = self.rope.chunk_at_byte(probe);
            if &bytes[at..at + chunk.len()] != chunk.as_bytes() {
                return false;
            }
        }
        let mut remaining = bytes;
        for chunk in self.rope.chunks() {
            let (prefix, suffix) = remaining.split_at(chunk.len());
            if prefix != chunk.as_bytes() {
                return false;
            }
            remaining = suffix;
        }
        true
    }

    fn edit_probe(&self, offset: Option<usize>) -> Option<usize> {
        Some(offset?.min(self.len_bytes().checked_sub(1)?))
    }

    pub fn len_bytes(&self) -> usize {
        self.rope.len_bytes()
    }

    pub fn len_utf16(&self) -> usize {
        self.rope.len_utf16_cu()
    }

    /// Includes the empty line after a terminal newline.
    pub fn line_count(&self) -> usize {
        self.rope.len_lines()
    }

    /// Includes the line terminators within the requested logical lines.
    pub fn line_bytes(&self, lines: Range<usize>) -> Option<Range<usize>> {
        if lines.start > lines.end || lines.end > self.line_count() {
            return None;
        }
        Some(self.rope.line_to_byte(lines.start)..self.rope.line_to_byte(lines.end))
    }

    pub fn byte_to_utf16(&self, byte: usize) -> Option<usize> {
        let scalar = self.byte_to_scalar(byte)?;
        Some(self.rope.char_to_utf16_cu(scalar))
    }

    /// Authored Unicode scalars; CR and LF, and combining marks, remain separate.
    pub fn len_scalars(&self) -> usize {
        self.rope.len_chars()
    }

    pub fn scalar_to_utf16(&self, offset: usize) -> Option<usize> {
        (offset <= self.len_scalars()).then(|| self.rope.char_to_utf16_cu(offset))
    }

    pub fn utf16_to_scalar(&self, offset: usize) -> Option<usize> {
        if offset > self.len_utf16() {
            return None;
        }
        let scalar = self.rope.utf16_cu_to_char(offset);
        (self.rope.char_to_utf16_cu(scalar) == offset).then_some(scalar)
    }

    pub fn utf16_to_byte(&self, offset: usize) -> Option<usize> {
        Some(self.rope.char_to_byte(self.utf16_to_scalar(offset)?))
    }

    /// Reads a source range without allocating or joining the underlying chunks.
    pub fn chunks(&self, bytes: Range<usize>) -> Option<impl Iterator<Item = &str>> {
        Some(self.rope.get_byte_slice(bytes)?.chunks())
    }

    /// Visit nonoverlapping exact matches in a UTF-16 range.
    /// Scratch space is bounded by a fixed window plus the query length.
    pub fn visit_literal_matches_utf16(
        &self,
        range: Range<usize>,
        needle: &str,
        mut visit: impl FnMut(Range<usize>) -> bool,
    ) -> Option<()> {
        if needle.is_empty() || range.start > range.end {
            return None;
        }
        let start = self.utf16_to_byte(range.start)?;
        let end = self.utf16_to_byte(range.end)?;
        if needle.len() > end - start {
            return Some(());
        }
        let width = needle.encode_utf16().count();
        let mut scan = |text: &str, byte_base: usize, eligible: usize| {
            let mut previous: Option<(usize, usize)> = None;
            for (offset, _) in text.match_indices(needle) {
                if offset >= eligible {
                    break;
                }
                let utf16 = match previous {
                    Some((byte_end, utf16_end)) if offset - byte_end <= 128 => {
                        utf16_end + text[byte_end..offset].encode_utf16().count()
                    }
                    _ => {
                        // A string match always starts on a scalar boundary.
                        let scalar = self.rope.byte_to_char(byte_base + offset);
                        self.rope.char_to_utf16_cu(scalar)
                    }
                };
                if !visit(utf16..utf16 + width) {
                    return None;
                }
                previous = Some((offset + needle.len(), utf16 + width));
            }
            Some(previous.map_or(eligible, |(byte_end, _)| eligible.max(byte_end)))
        };

        let mut chunks = self.chunks(start..end)?;
        let first = chunks.next().unwrap_or_default();
        let Some(second) = chunks.next() else {
            scan(first, start, first.len());
            return Some(());
        };

        // Keep at least one candidate-sized region after every drain, even
        // when the query is larger than the usual search window.
        let window_size = (128 * 1024).max(needle.len().saturating_mul(2));
        let mut window = String::with_capacity((end - start).min(window_size));
        window.push_str(first);
        let mut byte_base = start;
        for chunk in std::iter::once(second).chain(chunks) {
            window.push_str(chunk);
            if window.len() < window_size {
                continue;
            }
            let eligible = window.floor_char_boundary(window.len() - (needle.len() - 1));
            let Some(retired) = scan(&window, byte_base, eligible) else {
                return Some(());
            };
            // A match starting before the cutoff can consume the lookahead.
            // Resume after its end to preserve nonoverlapping Find All.
            window.drain(..retired);
            byte_base += retired;
        }
        scan(&window, byte_base, window.len());
        Some(())
    }

    fn byte_to_scalar(&self, byte: usize) -> Option<usize> {
        if byte > self.len_bytes() {
            return None;
        }
        let scalar = self.rope.byte_to_char(byte);
        (self.rope.char_to_byte(scalar) == byte).then_some(scalar)
    }

    fn replacing(&self, bytes: Range<usize>, replacement: &str) -> Option<Self> {
        let start = self.byte_to_scalar(bytes.start)?;
        let end = self.byte_to_scalar(bytes.end)?;
        if start > end {
            return None;
        }
        if start == end && replacement.is_empty() {
            return Some(self.clone());
        }
        let projection = self.rope.cached_projection().filter(|index| {
            SourceRevision::can_reuse_projection(&self.rope, &(start..end), replacement, index)
        });
        let mut text = self.rope.text.clone();
        text.remove(start..end);
        text.insert(start, replacement);
        let ranges = Change { after: bytes.start..bytes.start + replacement.len(), before: bytes.clone() };
        Some(Self {
            rope: Arc::new(SourceRevision::new(text, projection.as_ref())),
            recent_edit: Some(bytes.start),
            text_identity: Arc::new(TextIdentity {
                origin: Some(TextOrigin { before: Arc::downgrade(&self.text_identity), ranges: ranges.clone() }),
            }),
            change: Some(DirectChange { predecessor: Arc::downgrade(&self.rope), ranges }),
        })
    }
}

#[cfg(test)]
mod direct_change_retention {
    use super::*;

    #[test]
    fn direct_change_receipt_does_not_retain_predecessor_text() {
        let mut buffer = Buffer::new("old".repeat(100_000).as_str());
        let before = buffer.snapshot();
        let old_root = Arc::downgrade(&before.rope);
        let old_text = Arc::downgrade(&before.text_identity);
        buffer.replace(&before, 0..before.len_bytes(), "new").unwrap();
        let after = buffer.snapshot();
        assert!(after.change_from(&before).is_some());
        drop(before);
        assert!(old_root.upgrade().is_none());
        assert!(old_text.upgrade().is_none());
        assert_eq!(after.chunks(0..3).unwrap().collect::<String>(), "new");
    }
}

/// Source coordinates with each CRLF pair projected to one scalar.
///
/// Build explicitly on a worker when no live verified cache exists. Construction
/// then scans source once, storing only CRLF interior scalar positions and a
/// retained immutable rope. `try_new` never scans or waits for the cache lock.
/// It does not copy source text or change Buffer's synchronous opening path.
/// Bare CR, NUL, combining marks and astral characters each remain one scalar;
/// visible replacement glyphs and prose folding belong to the host projection.
pub struct SourceProjection {
    source: Snapshot,
    crlf: Arc<Vec<usize>>,
}

impl SourceProjection {
    pub fn new(source: Snapshot) -> Self {
        let crlf = source.rope.cached_projection().unwrap_or_else(|| {
            let index = Arc::new(Self::crlf_positions(source.rope.chunks()));
            source.rope.cache_projection(&index);
            index
        });
        Self { source, crlf }
    }

    /// Reuse a live verified vector without scanning or waiting for its cache lock.
    pub fn try_new(source: Snapshot) -> Option<Self> {
        let crlf = source.rope.cached_projection()?;
        Some(Self { source, crlf })
    }

    fn crlf_positions<'a>(chunks: impl Iterator<Item = &'a str>) -> Vec<usize> {
        let mut crlf = Vec::new();
        let mut scalar = 0;
        let mut previous_cr = false;
        for chunk in chunks {
            if chunk.is_empty() {
                continue;
            }
            if previous_cr && chunk.starts_with('\n') {
                crlf.push(scalar);
            }
            if chunk.is_ascii() {
                for (byte, _) in chunk.match_indices("\r\n") {
                    crlf.push(scalar + byte + 1);
                }
                scalar += chunk.len();
            } else {
                let mut through = 0;
                for (byte, _) in chunk.match_indices("\r\n") {
                    // Count each scalar span once; the CR is included and LF is not.
                    scalar += chunk[through..byte + 1].chars().count();
                    crlf.push(scalar);
                    through = byte + 1;
                }
                scalar += chunk[through..].chars().count();
            }
            previous_cr = chunk.ends_with('\r');
        }
        crlf
    }

    /// Check revision identity before attaching an asynchronously built index.
    pub fn matches(&self, source: &Snapshot) -> bool {
        self.source.same_revision(source)
    }

    pub fn len_scalars(&self) -> usize {
        self.source.len_scalars() - self.crlf.len()
    }

    pub fn scalar_to_utf16(&self, offset: usize) -> Option<usize> {
        if offset > self.len_scalars() {
            return None;
        }
        // Pair i ends at projected boundary crlf[i] - i. At that boundary
        // include the removed scalar, so adjacent pairs and EOF map after LF.
        let (mut low, mut high) = (0, self.crlf.len());
        while low < high {
            let middle = low + (high - low) / 2;
            if self.crlf[middle] - middle <= offset {
                low = middle + 1;
            } else {
                high = middle;
            }
        }
        self.source.scalar_to_utf16(offset + low)
    }

    pub fn utf16_to_scalar(&self, offset: usize) -> Option<usize> {
        let scalar = self.source.utf16_to_scalar(offset)?;
        let before = self.crlf.partition_point(|inside| *inside < scalar);
        // The source boundary between CR and LF has no projected counterpart.
        if self.crlf.get(before) == Some(&scalar) {
            return None;
        }
        Some(scalar - before)
    }
}
/// Owns the current revision. Hosts retain independent snapshots for readers.
pub struct Buffer {
    current: Snapshot,
}

impl Buffer {
    pub fn new(text: &str) -> Self {
        Self::with_rope(Rope::from_str(text))
    }

    pub fn from_reader(reader: impl io::Read) -> io::Result<Self> {
        Rope::from_reader(reader).map(Self::with_rope)
    }

    fn with_rope(text: Rope) -> Self {
        Self {
            current: Snapshot {
                rope: Arc::new(SourceRevision::new(text, None)),
                recent_edit: None,
                change: None,
                text_identity: Arc::new(TextIdentity { origin: None }),
            },
        }
    }

    pub fn snapshot(&self) -> Snapshot {
        self.current.clone()
    }

    pub fn is_current(&self, base: &Snapshot) -> bool {
        self.current.same_revision(base)
    }

    /// Publish a fresh revision sharing the saved text's rope nodes.
    pub fn restore(&mut self, base: &Snapshot, saved: &Snapshot) -> Result<(), EditError> {
        if !self.is_current(base) {
            return Err(EditError::StaleSnapshot);
        }
        self.current = Snapshot {
            rope: Arc::new(SourceRevision::new(saved.rope.text.clone(), saved.rope.cached_projection().as_ref())),
            recent_edit: saved.recent_edit,
            text_identity: Arc::clone(&saved.text_identity),
            change: base.restore_change(saved).map(|ranges| DirectChange {
                predecessor: Arc::downgrade(&base.rope), ranges,
            }),
        };
        Ok(())
    }

    pub fn replace(
        &mut self,
        base: &Snapshot,
        bytes: Range<usize>,
        replacement: &str,
    ) -> Result<Change, EditError> {
        if !self.is_current(base) {
            return Err(EditError::StaleSnapshot);
        }
        self.current = base
            .replacing(bytes.clone(), replacement)
            .ok_or(EditError::InvalidRange)?;
        Ok(Change {
            after: bytes.start..bytes.start + replacement.len(),
            before: bytes,
        })
    }

    /// Apply sorted UTF-8 replacements together against the same snapshot.
    pub fn replace_many(
        &mut self,
        base: &Snapshot,
        edits: impl IntoIterator<Item = (Range<usize>, impl AsRef<str>)>,
    ) -> Result<(), EditError> {
        if !self.is_current(base) {
            return Err(EditError::StaleSnapshot);
        }
        let mut changes = Vec::new();
        let mut through = 0;
        for (bytes, text) in edits {
            let start = base
                .byte_to_scalar(bytes.start)
                .ok_or(EditError::InvalidRange)?;
            let end = base
                .byte_to_scalar(bytes.end)
                .ok_or(EditError::InvalidRange)?;
            if start < through || end < start {
                return Err(EditError::InvalidRange);
            }
            through = end;
            if start != end || !text.as_ref().is_empty() {
                changes.push((start..end, text));
            }
        }
        if let Some((first, _)) = changes.first() {
            let recent_edit = Some(base.rope.char_to_byte(first.start));
            let mut projection = base.rope.cached_projection();
            let mut text = base.rope.text.clone();
            // Later replacements cannot move the earlier source coordinates.
            for (range, replacement) in changes.into_iter().rev() {
                if projection.as_ref().is_some_and(|index| {
                    !SourceRevision::can_reuse_projection(&text, &range, replacement.as_ref(), index)
                }) {
                    projection = None;
                }
                let start = range.start;
                text.remove(range);
                text.insert(start, replacement.as_ref());
            }
            self.current = Snapshot {
                rope: Arc::new(SourceRevision::new(text, projection.as_ref())),
                recent_edit,
                change: None,
                text_identity: Arc::new(TextIdentity { origin: None }),
            };
        }
        Ok(())
    }
}

#[cfg(all(feature = "markdown", any(feature = "ffi", test)))]
mod markdown {
    use super::Snapshot;
    use pulldown_cmark::{Event, Options, Parser, Tag, TagEnd};
    use serde_json::{Value, json};
    use std::borrow::Cow;
    use std::ops::Range;

    #[derive(Default)]
    struct Table {
        span: Range<usize>,
        rows: Vec<Vec<Value>>,
    }

    // A standalone include keeps the breaks on both sides of its authored row.
    fn is_file_reference_line(line: &str) -> bool {
        let Some(reference) = line.trim_start_matches([' ', '\t', '>']).trim_end().strip_prefix('@') else {
            return false;
        };
        let explicit = reference.strip_prefix("include")
            .filter(|tail| tail.starts_with([' ', '\t']));
        let target = explicit.map_or(reference, |tail| tail.trim_start_matches([' ', '\t']));
        let path = match target.as_bytes().first() {
            Some(b'"' | b'\'') => {
                let quote = target.as_bytes()[0] as char;
                let Some(inner) = target[1..].strip_suffix(quote) else { return false };
                if inner.contains(quote) { return false; }
                inner
            }
            _ if target.chars().any(|ch| ch.is_whitespace() || "<>()[]`\"',;!?".contains(ch)) => return false,
            _ => target,
        };
        !path.is_empty() && !path.starts_with('#') && !path.starts_with("//")
            && !path.contains(':') && !path.chars().any(char::is_control)
            && (explicit.is_some() || path.contains(['.', '/', '\\']))
    }

    fn markdown_literal_ranges(source: &str) -> Vec<Range<usize>> {
        let mut ranges = Vec::new();
        let masked = if source.contains('<') && source.contains(':') {
            let structure = hick_lang::structure::structure(source);
            ranges.extend(structure.blocks.into_iter().filter_map(|block| {
                (!matches!(block.name.as_str(),
                    "doc" | "when" | "session" | "user" | "assistant" | "observation"))
                    .then_some(block.content_from..block.content_to)
            }));
            let mut bytes = source.as_bytes().to_vec();
            for range in ranges.iter().cloned().chain(structure.tags.into_iter().map(|tag| tag.from..tag.to)) {
                for byte in &mut bytes[range] {
                    if !matches!(*byte, b'\r' | b'\n') { *byte = b' '; }
                }
            }
            Cow::Owned(String::from_utf8(bytes).expect("masked complete UTF-8 ranges"))
        } else {
            Cow::Borrowed(source)
        };
        let options = Options::ENABLE_TABLES | Options::ENABLE_YAML_STYLE_METADATA_BLOCKS;
        ranges.extend(Parser::new_ext(&masked, options).into_offset_iter().filter_map(|(event, span)| {
            matches!(event, Event::Code(_) | Event::Start(Tag::CodeBlock(_) | Tag::MetadataBlock(_)))
                .then_some(span)
        }));
        ranges.sort_unstable_by_key(|range| range.start);
        let mut merged: Vec<Range<usize>> = Vec::new();
        for range in ranges.into_iter().filter(|range| !range.is_empty()) {
            if let Some(previous) = merged.last_mut().filter(|previous| range.start <= previous.end) {
                previous.end = previous.end.max(range.end);
            } else {
                merged.push(range);
            }
        }
        merged
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_markdown_literals(source: *const Snapshot) -> *mut Vec<u8> {
        // SAFETY: the caller retains the immutable snapshot for the call.
        let Some(source) = (unsafe { source.as_ref() }) else { return std::ptr::null_mut(); };
        let text = source.rope.to_string();
        let spans: Vec<_> = markdown_literal_ranges(&text).into_iter().filter_map(|range| {
            Some([source.byte_to_utf16(range.start)?, source.byte_to_utf16(range.end)?])
        }).collect();
        Box::into_raw(Box::new(serde_json::to_vec(&spans).unwrap()))
    }

    // Tight list items do not emit Paragraph tags. The soft-break events
    // themselves identify the safe joins in all Markdown prose containers.
    fn prose_joins(source: &str) -> Vec<(usize, usize)> {
        if !source.contains('\n') {
            return Vec::new();
        }
        let masked = if source.contains('<') && source.contains(':') {
            let structure = hick_lang::structure::structure(source);
            let mut bytes = source.as_bytes().to_vec();
            let tags = structure.tags.into_iter().map(|tag| tag.from..tag.to);
            let payloads = structure.blocks.into_iter().filter_map(|block| {
                (!matches!(block.name.as_str(),
                    "doc" | "when" | "session" | "user" | "assistant" | "observation"))
                    .then_some(block.from..block.to)
            });
            for range in tags.chain(payloads) {
                for byte in &mut bytes[range] {
                    if !matches!(*byte, b'\r' | b'\n') {
                        *byte = b' ';
                    }
                }
            }
            Cow::Owned(String::from_utf8(bytes).expect("masked complete UTF-8 ranges"))
        } else {
            Cow::Borrowed(source)
        };
        let options = Options::ENABLE_TABLES | Options::ENABLE_TASKLISTS
            | Options::ENABLE_YAML_STYLE_METADATA_BLOCKS | Options::ENABLE_MATH;
        let mut pending = None;
        let mut link_depth = 0;
        let mut joins = Vec::new();
        for (event, span) in Parser::new_ext(&masked, options).into_offset_iter() {
            if let Some(next_line) = pending {
                if span.start >= next_line && !matches!(event, Event::End(_)) {
                    let skipped = &source[next_line..span.start];
                    // Escaped punctuation starts its text event after the
                    // backslash. Leave that byte visible with the punctuation.
                    let prefix = skipped.strip_suffix('\\').unwrap_or(skipped);
                    if prefix.bytes().all(|byte| matches!(byte, b' ' | b'\t' | b'>')) {
                        joins.push((next_line, prefix.len()));
                    }
                    pending = None;
                }
            }
            match event {
                Event::SoftBreak if link_depth == 0 && source.as_bytes()[span.end - 1] == b'\n' => {
                    let previous = source[..span.end - 1].rsplit('\n').next().unwrap();
                    let next = source[span.end..].split('\n').next().unwrap();
                    if !is_file_reference_line(previous) && !is_file_reference_line(next) {
                        pending = Some(span.end);
                    }
                }
                Event::Start(Tag::Link { .. } | Tag::Image { .. }) => link_depth += 1,
                Event::End(TagEnd::Link | TagEnd::Image) => link_depth -= 1,
                _ => {}
            }
        }
        joins
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_markdown_prose(data: *const u8, len: usize) -> *mut Vec<u8> {
        if data.is_null() || len == 0 || len > isize::MAX as usize {
            return std::ptr::null_mut();
        }
        // SAFETY: the caller lends len readable bytes for this call.
        let Ok(source) = std::str::from_utf8(unsafe { std::slice::from_raw_parts(data, len) }) else {
            return std::ptr::null_mut();
        };
        let mut joins = prose_joins(source).into_iter().peekable();
        let mut offset = 0;
        let mut lines = Vec::new();
        for (line, row) in source.split_inclusive('\n').enumerate() {
            offset += row.len();
            if joins.peek().is_some_and(|&(start, _)| start == offset) {
                let (_, prefix) = joins.next().unwrap();
                lines.push((line + 1, prefix));
            }
        }
        Box::into_raw(Box::new(serde_json::to_vec(&lines).unwrap()))
    }

    fn literal_cell(text: &str) -> bool {
        !text.is_empty()
            && !text.chars().any(|ch| {
                (ch.is_control() && ch != '\t')
                    || matches!(
                        ch,
                        '|' | '\\'
                            | '<'
                            | '>'
                            | '`'
                            | '*'
                            | '_'
                            | '$'
                            | '['
                            | ']'
                            | '&'
                            | '~'
                            | '\r'
                            | '\n'
                    )
            })
    }

    fn block_lines(
        snapshot: &Snapshot,
        source: &str,
        span: Range<usize>,
    ) -> Option<(usize, usize)> {
        let parser_end = span.start + source[span.clone()].trim_end().len();
        if parser_end <= span.start {
            return None;
        }
        let first = snapshot.rope.byte_to_line(span.start);
        let end = snapshot.rope.byte_to_line(parser_end - 1) + 1;
        let first_byte = snapshot.rope.line_to_byte(first);
        let end_byte = snapshot.rope.line_to_byte(end);
        (source[first_byte..span.start].trim().is_empty()
            && source[parser_end..end_byte].trim().is_empty())
        .then_some((first, end))
    }

    fn display_equation(
        snapshot: &Snapshot,
        source: &str,
        span: Range<usize>,
        body: &str,
    ) -> Option<Value> {
        let body = body.trim();
        if body.is_empty() || body.encode_utf16().count() > 4000 {
            return None;
        }
        let (first, end) = block_lines(snapshot, source, span)?;
        Some(json!({ "first": first, "end": end, "equation": body }))
    }

    fn has_rich_marker<'a>(
        chunks: impl IntoIterator<Item = &'a str>,
        equations: bool,
        inline_math: bool,
    ) -> bool {
        const CARRY: usize = b":math".len() - 1;
        let mut tail = [0; CARRY];
        for chunk in chunks {
            if chunk.contains('|') || inline_math && chunk.contains('$') {
                return true;
            }
            if !equations || chunk.is_empty() {
                continue;
            }
            if chunk.contains(":math")
                || !inline_math
                    && (chunk.contains("$$") || tail[CARRY - 1] == b'$' && chunk.starts_with('$'))
            {
                return true;
            }
            let bytes = chunk.as_bytes();
            let prefix = bytes.len().min(CARRY);
            if tail.contains(&b':') {
                let mut seam = [0; 2 * CARRY];
                seam[..CARRY].copy_from_slice(&tail);
                seam[CARRY..CARRY + prefix].copy_from_slice(&bytes[..prefix]);
                let seam = &seam[..CARRY + prefix];
                if seam.windows(5).any(|part| part == b":math") {
                    return true;
                }
            }
            if bytes.len() >= CARRY {
                tail.copy_from_slice(&bytes[bytes.len() - CARRY..]);
            } else {
                tail.copy_within(prefix.., 0);
                tail[CARRY - prefix..].copy_from_slice(bytes);
            }
        }
        false
    }

    fn block_index(snapshot: &Snapshot, equations: bool, inline_math: bool) -> Vec<Value> {
        if !has_rich_marker(snapshot.rope.chunks(), equations, inline_math) {
            return Vec::new();
        }
        let mut chunks = snapshot.rope.chunks();
        let first = chunks.next().unwrap_or("");
        let source = if first.len() == snapshot.len_bytes() {
            Cow::Borrowed(first)
        } else {
            let mut source = String::with_capacity(snapshot.len_bytes());
            source.push_str(first);
            source.extend(chunks);
            Cow::Owned(source)
        };
        let mut items = Vec::new();
        let mut inline = Vec::new();
        let mut excluded = Vec::<Range<usize>>::new();
        if source.contains(':') && source.contains('<') {
            for element in hick_lang::structure::element_blocks(&source) {
                if matches!(
                    element.name.as_str(),
                    "doc" | "when" | "session" | "user" | "assistant" | "observation"
                ) || element.from >= element.to
                    || excluded
                        .last()
                        .is_some_and(|range| element.from < range.end)
                {
                    continue;
                }
                if equations && element.name == "math" && element.closed {
                    items.extend(display_equation(
                        snapshot,
                        &source,
                        element.from..element.to,
                        &source[element.content_from..element.content_to],
                    ));
                }
                excluded.push(element.from..element.to);
            }
        }
        let mut excluded = excluded.into_iter().peekable();
        let mut current: Option<Table> = None;
        let intersects_verbatim = |span: &Range<usize>, excluded: &mut std::iter::Peekable<_>| {
            while excluded
                .peek()
                .is_some_and(|range: &Range<usize>| range.end <= span.start)
            {
                excluded.next();
            }
            excluded
                .peek()
                .is_some_and(|range: &Range<usize>| range.start < span.end)
        };
        let mut options = Options::ENABLE_TABLES;
        if equations || inline_math {
            options.insert(Options::ENABLE_MATH);
        }
        for (event, span) in Parser::new_ext(&source, options).into_offset_iter() {
            match event {
                Event::Start(Tag::Table(_)) => {
                    if !intersects_verbatim(&span, &mut excluded) {
                        current = Some(Table {
                            span,
                            rows: Vec::new(),
                        });
                    }
                }
                Event::Start(Tag::TableHead | Tag::TableRow) => {
                    if let Some(table) = current.as_mut() {
                        table.rows.push(Vec::new());
                    }
                }
                Event::Start(Tag::TableCell) => {
                    let Some(row) = current.as_mut().and_then(|table| table.rows.last_mut()) else {
                        continue;
                    };
                    let raw = &source[span.clone()];
                    let text = raw.trim_matches([' ', '\t']);
                    let start =
                        span.start + (raw.len() - raw.trim_start_matches([' ', '\t']).len());
                    let range = literal_cell(text).then(|| {
                        [
                            snapshot.byte_to_utf16(start),
                            snapshot.byte_to_utf16(start + text.len()),
                        ]
                    });
                    row.push(json!({ "text": text, "range": range }));
                }
                Event::End(TagEnd::Table) => {
                    let Some(table) = current.take() else {
                        continue;
                    };
                    if let Some((first, end)) = block_lines(snapshot, &source, table.span)
                        && !table.rows.is_empty()
                    {
                        items.push(json!({ "first": first, "end": end, "rows": table.rows }));
                    }
                }
                Event::DisplayMath(body)
                    if equations && current.is_none() && !intersects_verbatim(&span, &mut excluded) =>
                {
                    items.extend(display_equation(snapshot, &source, span, &body));
                }
                Event::InlineMath(body)
                    if inline_math && current.is_none() && !intersects_verbatim(&span, &mut excluded) =>
                {
                    let line = snapshot.rope.byte_to_line(span.start);
                    if snapshot.rope.byte_to_line(span.end - 1) == line
                        && !body.trim().is_empty()
                        && body.encode_utf16().count() <= 4000
                    {
                        inline.push(json!({"first": line, "end": line + 1, "equation": body.trim(),
                            "inline": [snapshot.byte_to_utf16(span.start), snapshot.byte_to_utf16(span.end)]}));
                    }
                }
                _ => {}
            }
        }
        items.sort_by_key(|value| value["first"].as_u64());
        let mut through = 0;
        items.retain(|value| {
            let first = value["first"].as_u64().unwrap();
            if first < through {
                return false;
            }
            through = value["end"].as_u64().unwrap();
            true
        });
        if !inline.is_empty() {
            inline.retain(|item| {
                let line = item["first"].as_u64();
                let next = items.partition_point(|block| block["end"].as_u64() <= line);
                items.get(next).is_none_or(|block| block["first"].as_u64() > line)
            });
            items.extend(inline);
            items.sort_by_key(|value| value["first"].as_u64());
        }
        items
    }

    fn opening_index(snapshot: &Snapshot, equations: bool, inline_math: bool) -> Vec<Value> {
        const UNITS: usize = 32_768;
        const LINES: usize = 128;
        if snapshot.len_utf16() <= UNITS {
            return Vec::new();
        }
        let Some(byte) = snapshot.utf16_to_byte(UNITS)
            .or_else(|| snapshot.utf16_to_byte(UNITS - 1))
        else {
            return Vec::new();
        };
        let line = snapshot.rope.byte_to_line(byte).min(LINES);
        let end = snapshot.rope.line_to_byte(line);
        let mut leading: String = snapshot.chunks(0..end).into_iter().flatten().collect();
        if leading.lines().next().is_some_and(|line| line.trim_start_matches('\u{feff}') == "---") {
            return Vec::new();
        }
        let mut through = 0;
        let mut complete = 0;
        for line in leading.split_inclusive('\n') {
            through += line.len();
            if line.trim().is_empty() {
                complete = through;
            }
        }
        if complete == 0 {
            return Vec::new();
        }
        leading.truncate(complete);
        let prefix = crate::Buffer::new(&leading).snapshot();
        let mut blocks = block_index(&prefix, equations, inline_math);
        for block in &mut blocks {
            if let Some(rows) = block.get_mut("rows").and_then(Value::as_array_mut) {
                for row in rows.iter_mut().filter_map(Value::as_array_mut) {
                    for cell in row.iter_mut().filter_map(Value::as_object_mut) {
                        cell.remove("range");
                    }
                }
            }
        }
        blocks
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_markdown_opening(
        source: *const Snapshot, equations: bool, inline_math: bool,
    ) -> *mut Vec<u8> {
        // SAFETY: the caller retains the immutable snapshot for the call.
        let Some(source) = (unsafe { source.as_ref() }) else {
            return std::ptr::null_mut();
        };
        Box::into_raw(Box::new(
            serde_json::to_vec(&opening_index(source, equations, inline_math)).unwrap(),
        ))
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_markdown_tables(source: *const Snapshot) -> *mut Vec<u8> {
        // SAFETY: the caller retains the immutable snapshot for the call.
        let Some(source) = (unsafe { source.as_ref() }) else {
            return std::ptr::null_mut();
        };
        Box::into_raw(Box::new(
            serde_json::to_vec(&block_index(source, false, false)).unwrap(),
        ))
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_markdown_blocks(source: *const Snapshot) -> *mut Vec<u8> {
        // SAFETY: the caller retains the immutable snapshot for the call.
        let Some(source) = (unsafe { source.as_ref() }) else {
            return std::ptr::null_mut();
        };
        Box::into_raw(Box::new(
            serde_json::to_vec(&block_index(source, true, false)).unwrap(),
        ))
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_markdown_rich(source: *const Snapshot) -> *mut Vec<u8> {
        // SAFETY: the caller retains the immutable snapshot for the call.
        let Some(source) = (unsafe { source.as_ref() }) else {
            return std::ptr::null_mut();
        };
        Box::into_raw(Box::new(
            serde_json::to_vec(&block_index(source, true, true)).unwrap(),
        ))
    }

    // Native widgets can read table geometry and cell text directly from the
    // same parser result used by the JSON entry points.
    #[cfg(feature = "ffi")]
    #[repr(C)]
    struct TableInfo {
        first_line: usize,
        end_line: usize,
        rows: usize,
        columns: usize,
    }

    #[cfg(feature = "ffi")]
    struct TableIndex {
        tables: Vec<Value>,
        // Inline previews use source offsets because many may share a wrapped
        // authored line. Display previews cover a range of authored rows.
        inline_equations: Vec<InlineEquation>,
        display_equations: Vec<DisplayEquation>,
    }

    #[cfg(feature = "ffi")]
    struct InlineEquation {
        line: usize,
        units: Range<usize>,
        tex: String,
    }

    #[cfg(feature = "ffi")]
    struct DisplayEquation {
        lines: Range<usize>,
        tex: String,
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_table_index(source: *const Snapshot) -> *mut TableIndex {
        // SAFETY: the caller retains the immutable snapshot for this call.
        let Some(source) = (unsafe { source.as_ref() }) else {
            return std::ptr::null_mut();
        };
        Box::into_raw(Box::new(TableIndex {
            tables: block_index(source, false, false),
            inline_equations: Vec::new(),
            display_equations: Vec::new(),
        }))
    }

    #[cfg(feature = "ffi")]
    fn typed_index(items: Vec<Value>) -> *mut TableIndex {
        let mut index = TableIndex {
            tables: Vec::new(),
            inline_equations: Vec::new(),
            display_equations: Vec::new(),
        };
        // The parser emits disjoint source ranges in authored order, including
        // all the inline matches within any one line.
        for mut item in items {
            if item["rows"].is_array() {
                index.tables.push(item);
                continue;
            }
            let Value::String(tex) = item["equation"].take() else {
                unreachable!("A rich block is a table or an equation")
            };
            let first = item["first"].as_u64().unwrap() as usize;
            if let Some(range) = item["inline"].as_array() {
                index.inline_equations.push(InlineEquation {
                    line: first,
                    units: range[0].as_u64().unwrap() as usize..range[1].as_u64().unwrap() as usize,
                    tex,
                });
            } else {
                index.display_equations.push(DisplayEquation {
                    lines: first..item["end"].as_u64().unwrap() as usize,
                    tex,
                });
            }
        }
        Box::into_raw(Box::new(index))
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_table_index_opening(
        source: *const Snapshot, math: bool,
    ) -> *mut TableIndex {
        // SAFETY: the caller retains the immutable snapshot for this call.
        let Some(source) = (unsafe { source.as_ref() }) else {
            return std::ptr::null_mut();
        };
        let items = opening_index(source, math, math);
        if items.is_empty() { std::ptr::null_mut() } else { typed_index(items) }
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_table_index_with_math(source: *const Snapshot) -> *mut TableIndex {
        // SAFETY: the caller retains the immutable snapshot for this call.
        let Some(source) = (unsafe { source.as_ref() }) else {
            return std::ptr::null_mut();
        };
        typed_index(block_index(source, true, true))
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_table_index_count(index: *const TableIndex) -> usize {
        // SAFETY: the caller retains the index for this call.
        unsafe { index.as_ref() }.map_or(0, |index| index.tables.len())
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_table_index_info(
        index: *const TableIndex,
        item: usize,
        out: *mut TableInfo,
    ) -> bool {
        // SAFETY: the caller retains the index and supplies writable output.
        let (Some(table), Some(out)) = (
            unsafe { index.as_ref() }.and_then(|index| index.tables.get(item)),
            unsafe { out.as_mut() },
        ) else {
            return false;
        };
        let rows = table["rows"].as_array().unwrap();
        *out = TableInfo {
            first_line: table["first"].as_u64().unwrap() as usize,
            end_line: table["end"].as_u64().unwrap() as usize,
            rows: rows.len(),
            columns: rows.first().and_then(Value::as_array).map_or(0, Vec::len),
        };
        true
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_table_index_cell(
        index: *const TableIndex,
        item: usize,
        row: usize,
        column: usize,
        len: *mut usize,
    ) -> *const u8 {
        // SAFETY: the caller retains the index and supplies writable length.
        let (Some(table), Some(len)) = (
            unsafe { index.as_ref() }.and_then(|index| index.tables.get(item)),
            unsafe { len.as_mut() },
        ) else {
            return std::ptr::null();
        };
        let Some(text) = table["rows"][row][column]["text"].as_str() else {
            return std::ptr::null();
        };
        *len = text.len();
        text.as_ptr()
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_table_index_cell_range(
        index: *const TableIndex,
        item: usize,
        row: usize,
        column: usize,
        out: *mut crate::ffi::HickEditorRange,
    ) -> bool {
        // SAFETY: the caller retains the index and supplies writable output.
        let (Some(table), Some(out)) = (
            unsafe { index.as_ref() }.and_then(|index| index.tables.get(item)),
            unsafe { out.as_mut() },
        ) else {
            return false;
        };
        let range = &table["rows"][row][column]["range"];
        let (Some(start), Some(end)) = (range[0].as_u64(), range[1].as_u64()) else {
            return false;
        };
        *out = crate::ffi::HickEditorRange {
            start: start as usize,
            end: end as usize,
        };
        true
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_table_index_close(index: *mut TableIndex) {
        if !index.is_null() {
            // SAFETY: the caller owns the index and releases it only once.
            drop(unsafe { Box::from_raw(index) });
        }
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_equation_at(
        index: *const TableIndex,
        row: usize,
        caret_utf16: usize,
        len: *mut usize,
        inline_math: *mut bool,
    ) -> *const u8 {
        // SAFETY: the caller retains the index and supplies distinct writable outputs.
        let (Some(index), Some(len), Some(inline_math)) = (
            unsafe { index.as_ref() },
            unsafe { len.as_mut() },
            unsafe { inline_math.as_mut() },
        ) else {
            return std::ptr::null();
        };
        let display = index.display_equations.partition_point(|item| item.lines.end <= row);
        if let Some(item) = index.display_equations.get(display).filter(|item| item.lines.contains(&row)) {
            *len = item.tex.len();
            *inline_math = false;
            return item.tex.as_ptr();
        }
        let inline = index.inline_equations.partition_point(|item| item.units.end <= caret_utf16);
        if let Some(item) = index.inline_equations.get(inline)
            .filter(|item| item.line == row && item.units.contains(&caret_utf16))
        {
            *len = item.tex.len();
            *inline_math = true;
            return item.tex.as_ptr();
        }
        std::ptr::null()
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_markdown_cell_is_literal(data: *const u8, length: usize) -> bool {
        if data.is_null() || length == 0 || length > isize::MAX as usize {
            return false;
        }
        // SAFETY: the caller supplies length readable bytes for this call.
        let bytes = unsafe { std::slice::from_raw_parts(data, length) };
        std::str::from_utf8(bytes).is_ok_and(|text| text.trim() == text && literal_cell(text))
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_markdown_tables_data(
        data: *const Vec<u8>,
        size: *mut usize,
    ) -> *const u8 {
        // SAFETY: data is owned by the caller and size is its writable output.
        let (Some(data), Some(size)) = (unsafe { data.as_ref() }, unsafe { size.as_mut() }) else {
            return std::ptr::null();
        };
        *size = data.len();
        data.as_ptr()
    }

    #[cfg(feature = "ffi")]
    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_markdown_tables_close(data: *mut Vec<u8>) {
        if !data.is_null() {
            // SAFETY: only the owner releases the handle.
            drop(unsafe { Box::from_raw(data) });
        }
    }

    #[cfg(test)]
    mod tests {
        use super::*;
        use crate::Buffer;

        #[test]
        fn markdown_fonts_keep_literal_ranges_separate() {
            let source = concat!(
                "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\r\n",
                "Unicode 😀 prose with `inline` code.\r\n\r\n",
                "> ~~~~\r\n> quoted code\r\n> ~~~~\r\n\r\n",
                "<h:output id=\"stdout\">\r\nresult\r\n</h:output>\r\n",
                "More prose.\r\n\r\n",
                "```\r\nunfinished fence\r\n"
            );
            let ranges = markdown_literal_ranges(source);
            let literals: Vec<_> = ranges.iter().map(|range| &source[range.clone()]).collect();
            assert!(literals.contains(&"`inline`"), "{literals:?}");
            for expected in ["quoted code", "result", "unfinished fence"] {
                assert!(literals.iter().any(|literal| literal.contains(expected)), "{literals:?}");
            }
            assert!(literals.iter().all(|span| !span.contains("prose")));
        }

        #[test]
        fn prose_joins_follow_markdown_containers_and_preserve_boundaries() {
            let source = concat!(
                "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\r\n",
                "- 😀 list item\r\n  with continuation\r\n- sibling\r\n",
                "  - nested\r\n    with nesting\r\n\r\n",
                "> quote\r\n> with quote text\r\n>\r\n",
                "> > deep quote\r\n> > with deep text\r\n>\r\n",
                "> 1. [x] quoted task\r\n>    with task text\r\n",
                "> 2. hard break  \r\n>    still separate\r\n\r\n",
                "Title over\r\ntwo lines\r\n===\r\n\r\n",
                "> ```\r\n> code line\r\n> code continuation\r\n> ```\r\n\r\n",
                "<h:file path=\"payload.md\">\r\n- literal\r\n  bytes\r\n</h:file>\r\n",
                "- escaped start\r\n  \\> literal\r\n\r\n",
                "</h:doc>\r\n",
            );
            let joined: Vec<_> = prose_joins(source)
                .into_iter()
                .map(|(at, prefix)| (&source[at..at + prefix], source[at + prefix..].lines().next().unwrap()))
                .collect();
            assert_eq!(joined, [
                ("  ", "with continuation"), ("    ", "with nesting"), ("> ", "with quote text"),
                ("> > ", "with deep text"), (">    ", "with task text"), ("", "two lines"),
                ("  ", "\\> literal"),
            ]);
        }

        #[test]
        fn prose_keeps_adjacent_file_references_on_their_own_lines() {
            let source = "wrapped\r\nprose\r\n@.instructions/start.md\r\n@include \"a plan.md\"\r\nnext\r\nparagraph\r\n";
            let joins: Vec<_> = prose_joins(source).into_iter()
                .map(|(at, _)| source[at..].lines().next().unwrap()).collect();
            assert_eq!(joins, ["prose", "paragraph"]);
        }

        #[test]
        fn opening_preview_is_bounded_and_withholds_cell_write_ranges() {
            let table = "| a | b |\r\n| --- | --- |\r\n| 1 | 2 |\r\n\r\n";
            let head = format!("😀 $x^2$\r\n\r\n{table}");
            let tail = format!("{}\r\n\r\n{table}", "filler\r\n".repeat(5000));
            let source = format!("{head}{tail}");
            let snapshot = Buffer::new(&source).snapshot();
            let opening = opening_index(&snapshot, true, true);
            let full = block_index(&snapshot, true, true);
            assert_eq!(opening.len(), 2);
            assert_eq!(full.len(), 3);
            assert_eq!(opening[0], full[0]);
            assert_eq!(opening[1]["first"], full[1]["first"]);
            assert_eq!(opening[1]["rows"][1][1], json!({"text": "2"}));
            assert!(full[1]["rows"][1][1]["range"].is_array());
            let front = Buffer::new(&format!("\u{feff}---\r\n{source}")).snapshot();
            assert!(opening_index(&front, true, true).is_empty());

            let verbatim = format!("\x3ch:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n\n\x3ch:copy id=\"literal\">\n\n{table}{tail}\n\x3c/h:copy>\n\x3c/h:doc>\n");
            assert!(opening_index(&Buffer::new(&verbatim).snapshot(), true, true).is_empty());
        }

        #[test]
        fn rich_marker_scan_carries_partial_delimiters_between_chunks() {
            assert!(has_rich_marker(["😀$", "$x^2"], true, false));
            assert!(has_rich_marker(
                ["😀:", "m", "a", "", "t", "h>"],
                true,
                false
            ));
            assert!(has_rich_marker(["note", "|"], false, false));
            assert!(has_rich_marker(["price", "$5"], false, true));
            assert!(!has_rich_marker(
                ["12:", "34 price", " $5", " :mat"],
                true,
                false
            ));
            assert!(!has_rich_marker(["😀:", "math>", "$", "$"], false, false));
        }

        #[test]
        fn table_cells_keep_utf16_source_ranges_and_skip_code() {
            let source = "😀 intro\r\n\r\n| City | Count |\r\n| --- | ---: |\r\n| Oslo | 3 |\r\n| **Rome** | 7 |\r\n\r\n```md\r\n| a | b |\r\n| --- | --- |\r\n```\r\n";
            let tables = block_index(&Buffer::new(source).snapshot(), false, false);
            assert_eq!(tables.len(), 1);
            assert_eq!(tables[0]["first"], 2);
            assert_eq!(tables[0]["end"], 6);
            let start = source[..source.find("3 |").unwrap()].encode_utf16().count();
            assert_eq!(
                tables[0]["rows"][1][1],
                json!({ "text": "3", "range": [start, start + 1] })
            );
            assert!(tables[0]["rows"][2][0]["range"].is_null());
        }

        #[test]
        fn hickory_verbatim_payload_does_not_create_a_table() {
            let source = "\x3ch:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n\n\x3ch:copy id=\"example\">\n\n| a | b |\n| - | - |\n| 1 | 2 |\n\n\x3c/h:copy>\n\n| a | b |\n| - | - |\n| 3 | 4 |\n\n\x3c/h:doc>\n";
            let tables = block_index(&Buffer::new(source).snapshot(), false, false);
            assert_eq!(tables.len(), 1);
            assert_eq!(tables[0]["rows"][1][0]["text"], "3");
        }

        #[test]
        fn independent_display_equations_have_authored_rows() {
            let text = "😀 prose $$no$$\r\n\r\n$$\r\nx^2 + y^2\r\n$$\r\n\r\n```text\r\n$$ignored$$\r\n```\r\n";
            let buffer = Buffer::new(text);
            assert!(block_index(&buffer.snapshot(), false, false).is_empty());
            assert_eq!(
                block_index(&buffer.snapshot(), true, false),
                vec![json!({
                    "first": 2, "end": 5, "equation": "x^2 + y^2"
                })]
            );
        }

        #[test]
        fn inline_equations_keep_each_exact_range_on_the_same_row() {
            let source = "😀 $x^2$ plus $y^2$, then `$literal$`.\r\n\r\n```txt\r\n$skip$\r\n```\r\n";
            let snapshot = Buffer::new(source).snapshot();
            assert!(block_index(&snapshot, true, false).is_empty());
            let index = block_index(&snapshot, true, true);
            assert_eq!(index.len(), 2);
            for (item, formula) in index.iter().zip(["x^2", "y^2"]) {
                let start = source[..source.find(&format!("${formula}$")).unwrap()].encode_utf16().count();
                assert_eq!(*item, json!({"first": 0, "end": 1, "inline": [start, start + 5], "equation": formula}));
            }
        }

        #[cfg(feature = "ffi")]
        #[test]
        fn native_equation_lookup_addresses_dense_rows_and_display_ranges() {
            let head = format!("😀 {} near $last^2$ after.", "$x$ word ".repeat(12_000));
            let source = format!("{head}\r\n\r\n$$\r\ny^2\r\n$$\r\n");
            let snapshot = Buffer::new(&source).snapshot();
            let index = unsafe { Box::from_raw(hick_editor_table_index_with_math(&snapshot)) };
            assert_eq!(index.inline_equations.len(), 12_001);
            let last = head[..head.find("$last^2$").unwrap()].encode_utf16().count();
            let at = |row, offset| {
                let mut length = 0;
                let mut inline = false;
                let text = unsafe { hick_editor_equation_at(&*index, row, offset, &mut length, &mut inline) };
                if text.is_null() {
                    None
                } else {
                    let bytes = unsafe { std::slice::from_raw_parts(text, length) };
                    Some((std::str::from_utf8(bytes).unwrap(), inline))
                }
            };
            assert_eq!(at(0, 3), Some(("x", true)));
            assert_eq!(at(0, last), Some(("last^2", true)));
            assert_eq!(at(0, last + 7), Some(("last^2", true)));
            assert_eq!(at(0, last + 8), None);
            assert_eq!(at(0, last - 1), None);
            assert_eq!(at(1, last), None);
            assert_eq!(at(2, 0), Some(("y^2", false)));
            assert_eq!(at(3, 0), Some(("y^2", false)));
            assert_eq!(at(4, 0), Some(("y^2", false)));
            assert_eq!(at(5, 0), None);
        }

        #[test]
        fn closed_hickory_math_keeps_its_full_source_range() {
            let text = "\x3ch:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n\n\x3ch:math>\nx^2\n\x3c/h:math>\n\n\x3ch:copy id=\"example\">\n\n$$ignored$$\n\n\x3c/h:copy>\n\n\x3c/h:doc>\n";
            let buffer = Buffer::new(text);
            assert_eq!(
                block_index(&buffer.snapshot(), true, false),
                vec![json!({
                    "first": 2, "end": 5, "equation": "x^2"
                })]
            );
        }
    }
}
