<editor:doc xmlns:editor="http://www.hickorydocs.com/1.0">
# Read and edit a large document from a host editor

For maintainers connecting a platform text surface to the Rust editor. A host
opens readable text, keeps an immutable snapshot for layout and background work,
and asks for the ranges it needs. Hosts choose fonts, shaping, wrapping, input
and rendering. Hickory can build table, equation and inline-content projections
against the same source coordinates as the text.

## Keep the text addressable by bytes and UTF-16

A rope indexes bytes, Unicode scalars, UTF-16 code units and source lines
without creating a contiguous copy for each operation. Cheap shared snapshots
let a worker read an old revision while the editor continues to accept input.
LF and CRLF delimit source lines. A host can apply its own rules for visual
line breaks. UTF-16 conversions require an exact scalar boundary because
rounding an offset inside an emoji would move the requested edit. Scalar
validation leaves grapheme navigation to host input behavior.

On each edit, remember where the first replacement began. A same-size
draft can often establish that it differs from a saved baseline by checking
the rope chunk near that byte, even for an edit late in a large file. If that
check finds equal bytes, fall back to the full exact comparison. This also
handles undo and comparison with an independently constructed snapshot.

Exact Find scans a borrowed chunk directly when one chunk is enough. Larger
ranges reuse one scratch window and keep the trailing bytes where a match
could continue in the next window. A visitor that accepts the first match can
stop before the rest of the document is copied. Translate nearby hits from
the preceding UTF-16 offset and use the rope index for distant ones.

<editor:copy id="editor-buffer-manifest">
[package]
name = "hick-editor"
version = "0.1.0"
edition.workspace = true
publish.workspace = true
license.workspace = true
repository.workspace = true
description = "Snapshot-based text engine for embeddable editors"

[features]
ffi = ["dep:hick-snippet-transform", "dep:serde_json"]
collaboration = ["dep:yrs"]
markdown = ["dep:hick-lang", "dep:pulldown-cmark", "dep:serde_json"]

[dependencies]
unicode-linebreak = "0.1.5"
unicode-segmentation = "1.13.3"
ropey = { version = "1.6.1", default-features = false, features = ["simd"] }
yrs = { version = "0.21", features = ["sync"], optional = true }
pulldown-cmark = { version = "0.12", default-features = false, optional = true }
serde_json = { version = "1", optional = true }
hick-lang = { path = "../hick-lang", optional = true }
hick-snippet-transform = { path = "../hick-snippet-transform", optional = true }
</editor:copy>

Cloning or restoring a snapshot can reuse the same rope root while the edit
revision changes. Compare the root for byte equality only. When two revisions
share individual chunks, skip the shared bytes and compare the remaining ones
in equal-sized slices. The slices can cross different chunk boundaries after
an edit. A matching probe or chunk never stands in for the rest of the text.
For literal Find, borrow a window inside one rope chunk or join only the
requested window when it spans chunks. Search the UTF-8 bytes and translate
only the matches back to UTF-16. Stop when the host has enough matches.

Accessibility APIs commonly count Unicode scalars while source selections use
UTF-16. Convert through the immutable rope's indexed counts, retaining EOF as a
valid position and refusing UTF-16 positions inside a surrogate pair. These are
authored-source coordinates: CR and LF each count once, an astral character
counts once, and combining marks remain separate scalars. A host that normalizes
line endings or folds prose must map that projection separately. The shared
conversion does not count a mounted editor's synthetic rendering metadata.

A source projection needs a second coordinate space when CRLF becomes one
native character. Build an explicit `SourceProjection` from a retained snapshot,
recording only positions inside CRLF pairs. Queries binary-search those removed
positions and use the rope's authored coordinates. Reject both surrogate halves
and the source boundary inside CRLF; accept EOF and adjacent pairs. Cold construction
is linear and must run off the input path. Search each chunk for the ASCII CRLF
byte pair and count disjoint scalar spans instead of decoding every character
through the rope iterator. ASCII chunks use byte offsets directly, avoiding a
scalar count per pair in dense CRLF input. Carry a trailing CR across chunk boundaries, including
empty chunks, so segmentation cannot change the index. The focused partition
test compares every split and several chunk widths with an independent
character-by-character reference. Revision identity prevents attaching
an index computed for a different source. Bare CR/NUL replacement glyphs and
prose-folded spaces preserve scalar counts and remain host rendering choices.

Keep the optional projection vector in a weak cache beside each immutable
rope revision. Snapshots alone must not pin a full CRLF index for every Undo
revision. `try_new` only upgrades a live cached vector; a busy cache, expired
vector or unproven edit is a miss, requiring normal worker construction.
The cache uses `try_lock` and never waits for another builder. Duplicate worker
builds remain valid for their own immutable source; admission still compares
exact source revision identity.

Reuse a vector across a verified edit only when every CRLF interior keeps its
scalar position. A CRLF-free vector can survive changes anywhere, and edits
after the final pair can change length. Before a later pair, require unchanged
scalar count and no touched pair. Check replacement bytes and both source joins
for a newly formed CRLF, including deletion that joins a bare CR and LF. Apply
these checks against each actual intermediate rope during a batch; conservatively
stop reusing after the first miss. Restore may reuse a saved live vector while
publishing a fresh source identity. Rope byte/UTF-16 metrics always come from
the new revision, even when an astral character becomes one ASCII scalar.

A host announcing one edit should not copy a million-line document merely to
rediscover the replacement it just made. Retain a receipt with the new snapshot:
the predecessor's weak revision identity and the authored UTF-8 ranges before
and after replacement. Querying that exact predecessor takes constant work and
returns no text. The weak reference prevents the receipt from retaining a chain
of source revisions. It also keeps the old identity allocation from being reused
while a receipt exists. Equal bytes are insufficient: an unrelated snapshot or a
missed intermediate revision cannot establish the range.

Receipts describe the replacement operation, not a minimal byte difference:
replacing text with identical bytes still has an exact receipt. Empty insertion
keeps the same revision. To handle Undo/Redo without comparing bytes, give each
text state a separate immutable identity token. A single replacement records its
ranges and only a weak predecessor token. Restoring saved text shares its token
while publishing a fresh source revision. If the current text directly came from
the saved token, invert that replacement. If the saved text directly came from
the current token, use its forward ranges. The same token proves an empty change.
These checks take constant work and retain no predecessor text or snapshot.

The text token preserves the original relationship through repeated Undo/Redo
and a multi-level history walk; it never authorizes a stale write or worker result.
Those checks still use exact source-revision identity. Independently opened equal
bytes have different tokens. Grouped replacements and restores between unrelated
or nonadjacent text states publish no receipt. A miss requires separately
scheduled reconciliation or the host's own validated transaction data. Never
interpret a miss as “no change,” perform an implicit full scan on the input path, or apply raw byte ranges directly to a
normalized accessibility projection. CRLF joins can change projected neighbors.

## Plan a linked edit against the retained source

A linked field is an authored UTF-16 range and a tab order index. Share
the source-range calculation across native hosts. A host still interprets
its own keyboard and composition events and applies the prepared edits
through its native history.

Check the layout and mirror text before projecting an edit. Empty fields
can share a source offset. Parent IDs distinguish containment from adjacency.
Keep empty siblings in declaration order and combine insertions at the same
offset. A child edit expands the ranges of its ancestors. Typing over a parent
retires its old child stops, and the exit follows the inserted text. Preview
the batch before returning it so a replacement that joins a CRLF pair cannot
strand a field boundary inside the line ending.

<editor:copy id="editor-linked-field-plan">
use crate::{Buffer, Snapshot};
use std::{collections::HashMap, ops::Range};

pub(crate) const FIELD_LIMIT: usize = 4096;
const TEXT_BUDGET: usize = 1_048_576;
const DEPTH_LIMIT: usize = 64;

#[repr(C)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) struct FlatField {
    pub from: usize,
    pub to: usize,
    pub index: usize,
}

impl FlatField {
    pub fn with_identity(self, id: usize) -> LinkedField {
        LinkedField {
            from: self.from,
            to: self.to,
            index: self.index,
            id,
            parent: 0,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) struct LinkedField {
    pub from: usize,
    pub to: usize,
    pub index: usize,
    pub id: usize,
    pub parent: usize,
}

impl From<LinkedField> for FlatField {
    fn from(field: LinkedField) -> Self {
        Self {
            from: field.from,
            to: field.to,
            index: field.index,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) struct LinkedReplacement {
    pub from: usize,
    pub to: usize,
    pub copies: usize,
}

pub(crate) struct LinkedPlan {
    pub fields: Vec<LinkedField>,
    pub edits: Vec<LinkedReplacement>,
    pub caret: usize,
}

fn cut(source: &Snapshot, at: usize) -> Option<usize> {
    let byte = source.utf16_to_byte(at)?;
    let scalar = source.byte_to_scalar(byte)?;
    let crlf = scalar
        .checked_sub(1)
        .and_then(|before| source.rope.get_char(before))
        == Some('\r')
        && source.rope.get_char(scalar) == Some('\n');
    (!crlf).then_some(byte)
}

struct FieldLayout {
    ancestry: Vec<Vec<usize>>,
    values: Vec<String>,
}

// Siblings occupy disjoint parts of a source range. A child may occupy
// the same range as its parent, even when both are empty.
fn validate_layout(source: &Snapshot, fields: &[LinkedField]) -> Option<FieldLayout> {
    if fields.is_empty() || fields.len() > FIELD_LIMIT {
        return None;
    }
    let ids: HashMap<_, _> = fields
        .iter()
        .enumerate()
        .map(|(i, field)| (field.id, i))
        .collect();
    if ids.len() != fields.len() || ids.contains_key(&0) {
        return None;
    }

    let mut ancestry = Vec::with_capacity(fields.len());
    let mut sibling_ends = HashMap::<usize, usize>::new();
    let mut exit = false;
    let mut text_budget = TEXT_BUDGET;
    let mut values = Vec::with_capacity(fields.len());
    for field in fields {
        let through = sibling_ends.entry(field.parent).or_default();
        if field.from < *through || field.to < field.from {
            return None;
        }
        *through = field.to;
        let start = cut(source, field.from)?;
        let end = cut(source, field.to)?;
        let mut parents = Vec::new();
        let mut child = field;
        while child.parent != 0 {
            let &ordinal = ids.get(&child.parent)?;
            let parent = &fields[ordinal];
            if parents.len() == DEPTH_LIMIT
                || parent.index == 0
                || parent.index == field.index
                || parent.from > child.from
                || parent.to < child.to
            {
                return None;
            }
            parents.push(ordinal);
            child = parent;
        }
        ancestry.push(parents);
        if field.index == 0 {
            if exit || start != end {
                return None;
            }
            exit = true;
        }
        text_budget = text_budget.checked_sub(end - start)?;
        values.push(source.chunks(start..end)?.collect());
    }
    (exit && fields.len() > 1).then_some(FieldLayout { ancestry, values })
}

fn validate(source: &Snapshot, fields: &[LinkedField]) -> Option<Vec<Vec<usize>>> {
    let layout = validate_layout(source, fields)?;
    let mut mirrors = HashMap::<usize, &str>::new();
    for (field, value) in fields.iter().zip(&layout.values) {
        if mirrors.insert(field.index, value).is_some_and(|previous| previous != value) {
            return None;
        }
    }
    Some(layout.ancestry)
}

pub(crate) fn fields_valid(source: &Snapshot, fields: &[LinkedField]) -> bool {
    validate(source, fields).is_some()
}

struct FieldEdit {
    range: LinkedReplacement,
    owners: Vec<usize>,
    start: usize,
}

pub(crate) fn plan(
    source: &Snapshot,
    fields: &[LinkedField],
    active: usize,
    range: Range<usize>,
    text: &str,
) -> Option<LinkedPlan> {
    let ancestry = validate(source, fields)?;
    if active == 0 || range.start > range.end {
        return None;
    }
    let origin = fields.iter().position(|field| {
        field.index == active && field.from <= range.start && range.end <= field.to
    })?;
    let relative_start = range.start - fields[origin].from;
    let relative_end = range.end - fields[origin].from;
    let unchanged = source
        .chunks(cut(source, range.start)?..cut(source, range.end)?)?
        .flat_map(str::bytes)
        .eq(text.bytes());
    let copies = fields.iter().filter(|field| field.index == active).count();
    if text.len().checked_mul(copies)? > TEXT_BUDGET {
        return None;
    }
    let units = text.encode_utf16().count();
    let delta = isize::try_from(units).ok()? - isize::try_from(range.end - range.start).ok()?;
    let contains = |parent, child: usize| parent == child || ancestry[child].contains(&parent);
    let mut owners: Vec<_> = fields
        .iter()
        .enumerate()
        .filter(|(_, field)| field.index == active)
        .collect();
    owners.sort_by_key(|(ordinal, field)| (field.from, field.to, *ordinal));
    let mut edits: Vec<FieldEdit> = Vec::with_capacity(copies);
    let mut shift = 0isize;
    let mut caret = 0;
    for (ordinal, field) in owners {
        let from = field.from + relative_start;
        let to = field.from + relative_end;
        let start = from.checked_add_signed(shift)?;
        if ordinal == origin {
            caret = start.checked_add(units)?;
        }
        if let Some(last) = edits
            .last_mut()
            .filter(|last| from == to && last.range.from == from && last.range.to == to)
        {
            last.range.copies += 1;
            last.owners.push(ordinal);
        } else {
            if edits.last().is_some_and(|last| last.range.to > from) {
                return None;
            }
            edits.push(FieldEdit {
                range: LinkedReplacement {
                    from,
                    to,
                    copies: 1,
                },
                owners: vec![ordinal],
                start,
            });
        }
        shift = shift.checked_add(delta)?;
    }

    // An edit expands its surviving ancestors. An exit within a replaced
    // field follows the inserted text, while retired children leave Tab order.
    let keep: Vec<_> = fields
        .iter()
        .enumerate()
        .map(|(i, field)| {
            unchanged
                || field.index == 0
                || !ancestry[i]
                    .iter()
                    .any(|&ancestor| fields[ancestor].index == active)
        })
        .collect();
    let map = |ordinal: usize, at: usize, end: bool| -> Option<usize> {
        let index = edits.partition_point(|edit| edit.range.to < at);
        if let Some(edit) = edits.get(index).filter(|edit| edit.range.from <= at) {
            let LinkedReplacement { from, to, copies } = edit.range;
            let related = |&owner: &usize| contains(ordinal, owner);
            let exit = |&owner: &usize| fields[ordinal].index == 0 && contains(owner, ordinal);
            let left = edit.owners.iter().position(related);
            let right = edit.owners.iter().rposition(related).map(|i| i + 1);
            let count = if let Some(count) = if end { right } else { left } {
                count
            } else if let Some(last) = edit.owners.iter().rposition(exit) {
                last + 1
            } else if from == to {
                edit.owners
                    .iter()
                    .take_while(|&&owner| owner < ordinal)
                    .count()
            } else if at == to {
                copies
            } else {
                0
            };
            return edit.start.checked_add(units.checked_mul(count)?);
        }
        let Some(prior) = index.checked_sub(1).and_then(|i| edits.get(i)) else { return Some(at) };
        prior.start.checked_add(units.checked_mul(prior.range.copies)?)?.checked_add(at - prior.range.to)
    };
    let next = fields
        .iter()
        .copied()
        .enumerate()
        .filter(|(i, _)| keep[*i])
        .map(|(ordinal, field)| {
            let parent = ancestry[ordinal]
                .iter()
                .find(|&&ancestor| keep[ancestor])
                .map_or(0, |&ancestor| fields[ancestor].id);
            Some(LinkedField {
                from: map(ordinal, field.from, false)?,
                to: map(ordinal, field.to, true)?,
                parent,
                ..field
            })
        })
        .collect::<Option<Vec<_>>>()?;
    let edits: Vec<_> = edits.into_iter().map(|edit| edit.range).collect();
    let preview_edits = edits
        .iter()
        .map(|edit| {
            Some((
                cut(source, edit.from)?..cut(source, edit.to)?,
                text.repeat(edit.copies),
            ))
        })
        .collect::<Option<Vec<_>>>()?;
    let mut preview = Buffer {
        current: source.clone(),
    };
    preview.replace_many(source, preview_edits).ok()?;
    let after = preview.snapshot();
    validate(&after, &next)?;
    cut(&after, caret)?;
    Some(LinkedPlan {
        fields: next,
        edits,
        caret,
    })
}
</editor:copy>

The focused tests place a caret in the second mirror after an emoji, keep
adjacent empty field ranges distinct, and refuse a split surrogate or an
edit that would move a field boundary inside CRLF.

When a provider attaches a program to a mirror, only its ordinary occurrences
accept input. Evaluate the dependency groups against the prospective field text.
The resulting text replacements and updated positions are one previewed plan.

<editor:copy id="editor-computed-field-plan">
#[cfg(feature = "ffi")]
pub(crate) mod computed {
    use super::*;
    use serde_json::{Value, json};
    use std::collections::{BTreeMap, BTreeSet, VecDeque};

    #[derive(Clone)]
    pub(crate) struct Field {
        layout: LinkedField,
        program: Option<Value>,
        scope_exit: bool,
    }

    const METADATA_BUDGET: usize = 2 * TEXT_BUDGET;

    pub(crate) fn read(bytes: &[u8]) -> Option<Vec<Field>> {
        if bytes.len() > METADATA_BUDGET {
            return None;
        }
        let rows: Vec<Value> = serde_json::from_slice(bytes).ok()?;
        if rows.is_empty() || rows.len() > FIELD_LIMIT {
            return None;
        }
        let number = |row: &Value, key: &str| usize::try_from(row[key].as_u64()?).ok();
        rows.into_iter()
            .map(|row| {
                Some(Field {
                    layout: LinkedField {
                        from: number(&row, "from")?,
                        to: number(&row, "to")?,
                        index: number(&row, "index")?,
                        id: number(&row, "id")?,
                        parent: number(&row, "parent")?,
                    },
                    scope_exit: row["scopeExit"].as_bool() == Some(true),
                    program: row
                        .get("transform")
                        .filter(|value| !value.is_null())
                        .cloned(),
                })
            })
            .collect()
    }

    struct Group {
        ordinary: Vec<usize>,
        derived: Vec<usize>,
    }

    // A derived occurrence nested in another field contributes to that parent's
    // input. Visit dependency groups first and reject cycles before editing.
    fn groups(fields: &[Field], ancestry: &[Vec<usize>], keep: &[bool]) -> Option<Vec<Group>> {
        let mut groups = BTreeMap::<usize, Group>::new();
        let mut dependencies = BTreeMap::<usize, BTreeSet<usize>>::new();
        let mut parents = BTreeMap::<usize, Vec<usize>>::new();
        let mut edges = 0;
        for (ordinal, field) in fields.iter().enumerate().filter(|(i, _)| keep[*i]) {
            let index = field.layout.index;
            if index == 0 || field.scope_exit {
                if field.program.is_some() || field.layout.from != field.layout.to {
                    return None;
                }
                continue;
            }
            let group = groups.entry(index).or_insert_with(|| Group {
                ordinary: Vec::new(),
                derived: Vec::new(),
            });
            if field.program.is_none() {
                group.ordinary.push(ordinal);
                continue;
            }
            group.derived.push(ordinal);
            for &ancestor in ancestry[ordinal].iter().filter(|&&ancestor| keep[ancestor]) {
                let parent = &fields[ancestor];
                let target = parent.layout.index;
                if parent.program.is_some() || target == index {
                    return None;
                }
                if dependencies.entry(target).or_default().insert(index) {
                    edges += 1;
                    if edges > FIELD_LIMIT {
                        return None;
                    }
                    parents.entry(index).or_default().push(target);
                }
            }
        }
        if groups.values().any(|group| group.ordinary.is_empty()) {
            return None;
        }
        let mut ready: VecDeque<_> = groups
            .keys()
            .copied()
            .filter(|key| !dependencies.contains_key(key))
            .collect();
        let expected = groups.len();
        let mut ordered = Vec::with_capacity(expected);
        while let Some(index) = ready.pop_front() {
            ordered.push(groups.remove(&index)?);
            for parent in parents.remove(&index).unwrap_or_default() {
                let waiting = dependencies.get_mut(&parent)?;
                waiting.remove(&index);
                if waiting.is_empty() {
                    ready.push_back(parent);
                }
            }
        }
        (ordered.len() == expected).then_some(ordered)
    }

    fn base(source: &Snapshot, fields: &[Field], work: &mut usize) -> Option<FieldLayout> {
        let locations: Vec<_> = fields.iter().map(|field| field.layout).collect();
        let layout = validate_layout(source, &locations)?;
        for group in groups(fields, &layout.ancestry, &vec![true; fields.len()])? {
            let sample = &layout.values[group.ordinary[0]];
            if group.ordinary.iter().any(|&i| &layout.values[i] != sample) {
                return None;
            }
            for i in group.derived {
                let rendered = hick_snippet_transform::apply_with_budget(
                    fields[i].program.as_ref()?,
                    sample,
                    work,
                )
                .ok()?;
                if rendered != layout.values[i] {
                    return None;
                }
            }
        }
        Some(layout)
    }

    pub(crate) fn valid(source: &Snapshot, fields: &[Field]) -> bool {
        base(source, fields, &mut 0).is_some()
    }

    struct Piece {
        from: usize,
        to: usize,
        field: usize,
        text: String,
    }

    struct Edit {
        from: usize,
        to: usize,
        text: String,
        start: usize,
        units: usize,
        pieces: Vec<(usize, Range<usize>)>,
    }

    fn project(
        source: &Snapshot,
        field: LinkedField,
        pieces: &[&Piece],
        original: &str,
    ) -> Option<String> {
        let start = cut(source, field.from)?;
        let mut result = String::with_capacity(original.len());
        let mut through = 0;
        for piece in pieces {
            let from = cut(source, piece.from)?.checked_sub(start)?;
            let to = cut(source, piece.to)?.checked_sub(start)?;
            result.push_str(original.get(through..from)?);
            result.push_str(&piece.text);
            if result.len() > TEXT_BUDGET {
                return None;
            }
            through = to;
        }
        result.push_str(original.get(through..)?);
        (result.len() <= TEXT_BUDGET).then_some(result)
    }

    fn combine(mut pieces: Vec<Piece>) -> Option<Vec<Edit>> {
        pieces.sort_by_key(|piece| (piece.from, piece.field));
        let mut edits: Vec<Edit> = Vec::new();
        let mut before = 0;
        let mut after = 0;
        for piece in pieces {
            if let Some(edit) = edits.last_mut().filter(|edit| edit.from == piece.from) {
                if edit.to > edit.from && piece.to > piece.from {
                    return None;
                }
                edit.to = edit.to.max(piece.to);
                let end = edit.units + piece.text.encode_utf16().count();
                edit.pieces.push((piece.field, edit.units..end));
                edit.units = end;
                edit.text.push_str(&piece.text);
                before = edit.to;
                after = edit.start + edit.units;
            } else {
                let start = after.checked_add(piece.from.checked_sub(before)?)?;
                let units = piece.text.encode_utf16().count();
                before = piece.to;
                after = start + units;
                edits.push(Edit {
                    from: piece.from,
                    to: piece.to,
                    text: piece.text,
                    start,
                    units,
                    pieces: vec![(piece.field, 0..units)],
                });
            }
        }
        Some(edits)
    }

    pub(crate) fn plan(
        source: &Snapshot,
        fields: &[Field],
        active: usize,
        range: Range<usize>,
        text: &str,
    ) -> Option<Vec<u8>> {
        let mut work = 0;
        let layout = base(source, fields, &mut work)?;
        let owns = |parent: usize, child: usize| {
            parent == child || layout.ancestry[child].contains(&parent)
        };
        if active == 0 || range.start > range.end {
            return None;
        }
        let origin = fields.iter().position(|field| {
            field.program.is_none()
                && !field.scope_exit
                && field.layout.index == active
                && field.layout.from <= range.start
                && range.end <= field.layout.to
        })?;
        let start = range.start - fields[origin].layout.from;
        let stop = range.end - fields[origin].layout.from;
        let unchanged = source
            .chunks(cut(source, range.start)?..cut(source, range.end)?)?
            .flat_map(str::bytes)
            .eq(text.bytes());
        let mut keep: Vec<_> = fields
            .iter()
            .enumerate()
            .map(|(i, field)| {
                unchanged
                    || field.layout.index == 0 || field.scope_exit
                    || !layout.ancestry[i]
                        .iter()
                        .any(|&ancestor| fields[ancestor].layout.index == active)
            })
            .collect();
        let ordinary: BTreeSet<_> = fields
            .iter()
            .enumerate()
            .filter(|(i, field)| keep[*i] && field.program.is_none())
            .map(|(_, field)| field.layout.index)
            .collect();
        for (i, field) in fields.iter().enumerate() {
            keep[i] &= field.program.is_none() || ordinary.contains(&field.layout.index);
        }

        let mut budget = TEXT_BUDGET;
        let mut pieces = Vec::new();
        let mut append = |pieces: &mut Vec<Piece>, from, to, field, text: String| {
            budget = budget.checked_sub(text.len())?;
            pieces.push(Piece {
                from,
                to,
                field,
                text,
            });
            Some(())
        };
        for (i, field) in fields
            .iter()
            .enumerate()
            .filter(|(_, field)| field.program.is_none() && !field.scope_exit && field.layout.index == active)
        {
            append(
                &mut pieces,
                field.layout.from + start,
                field.layout.from + stop,
                i,
                text.to_owned(),
            )?;
        }

        // Read a parent's projected value from every change under that occurrence.
        // Keep unrelated source out of this work, including very large documents.
        let mut projected_work = TEXT_BUDGET;
        for group in groups(fields, &layout.ancestry, &keep)? {
            if group.derived.is_empty() {
                continue;
            }
            let mut value = None;
            for i in group.ordinary {
                let mut children: Vec<_> =
                    pieces.iter().filter(|piece| owns(i, piece.field)).collect();
                children.sort_by_key(|piece| (piece.from, piece.field));
                projected_work = projected_work
                    .checked_sub(layout.values[i].len())?
                    .checked_sub(children.len())?;
                let projected = project(source, fields[i].layout, &children, &layout.values[i])?;
                if value.as_ref().is_some_and(|sample| sample != &projected) {
                    return None;
                }
                value = Some(projected);
            }
            let value = value?;
            for i in group.derived {
                let field = &fields[i];
                let derived = hick_snippet_transform::apply_with_budget(
                    field.program.as_ref()?,
                    &value,
                    &mut work,
                )
                .ok()?;
                if derived != layout.values[i] {
                    append(&mut pieces, field.layout.from, field.layout.to, i, derived)?;
                }
            }
        }

        let edits = combine(pieces)?;
        let caret = edits.iter().find_map(|edit| {
            edit.pieces
                .iter()
                .find(|(i, _)| *i == origin)
                .map(|(_, units)| edit.start + units.end)
        })?;
        let map = |i: usize, offset: usize, end: bool| -> Option<usize> {
            let index = edits.partition_point(|edit| {
                edit.to < offset || (edit.from < edit.to && edit.to == offset)
            });
            if let Some(edit) = edits.get(index).filter(|edit| edit.from <= offset) {
                let related = |(owner, _): &&(usize, Range<usize>)| owns(i, *owner);
                let range = if end {
                    edit.pieces.iter().rfind(related)
                } else {
                    edit.pieces.iter().find(related)
                };
                let units = if let Some((_, range)) = range {
                    if end { range.end } else { range.start }
                } else if let Some((_, range)) = edit
                    .pieces
                    .iter()
                    .rfind(|(owner, _)| (fields[i].layout.index == 0 || fields[i].scope_exit) && owns(*owner, i))
                {
                    range.end
                } else {
                    edit.pieces
                        .iter()
                        .take_while(|(owner, _)| *owner < i)
                        .last()
                        .map_or(0, |(_, range)| range.end)
                };
                return Some(edit.start + units);
            }
            let Some(previous) = index.checked_sub(1).and_then(|i| edits.get(i)) else {
                return Some(offset);
            };
            Some(previous.start + previous.units + offset - previous.to)
        };

        let next = fields
            .iter()
            .enumerate()
            .filter(|(i, _)| keep[*i])
            .map(|(i, field)| {
                let parent = layout.ancestry[i]
                    .iter()
                    .find(|&&p| keep[p])
                    .map_or(0, |&p| fields[p].layout.id);
                Some(Field {
                    layout: LinkedField {
                        from: map(i, field.layout.from, false)?,
                        to: map(i, field.layout.to, true)?,
                        parent,
                        ..field.layout
                    },
                    program: field.program.clone(),
                    scope_exit: field.scope_exit,
                })
            })
            .collect::<Option<Vec<_>>>()?;
        let preview_edits = edits
            .iter()
            .map(|edit| Some((cut(source, edit.from)?..cut(source, edit.to)?, &edit.text)))
            .collect::<Option<Vec<_>>>()?;
        let mut preview = Buffer {
            current: source.clone(),
        };
        preview.replace_many(source, preview_edits).ok()?;
        let after = preview.snapshot();
        cut(&after, caret)?;
        base(&after, &next, &mut work)?;

        let fields: Vec<_> = next.into_iter().map(write_field).collect();
        let edits: Vec<_> = edits
            .into_iter()
            .map(|edit| json!({ "from": edit.from, "to": edit.to, "text": edit.text }))
            .collect();
        serde_json::to_vec(&json!({ "fields": fields, "edits": edits, "caret": caret })).ok()
    }
    fn write_field(field: Field) -> Value {
        let LinkedField { from, to, index, id, parent } = field.layout;
        json!({ "from": from, "to": to, "index": index, "id": id, "parent": parent,
            "transform": field.program, "scopeExit": field.scope_exit })
    }

    struct Scope<'a> {
        indices: Vec<usize>,
        exit_index: usize,
        exit_id: usize,
        outer_active: usize,
        raw: &'a Value,
    }

    fn scopes<'a>(rows: &'a [Value], fields: &[Field], active: usize) -> Option<Vec<Scope<'a>>> {
        if rows.len() > 32 {
            return None;
        }
        let number = |raw: &Value, key| usize::try_from(raw[key].as_u64()?).ok();
        let mut scopes: Vec<Scope<'a>> = Vec::new();
        let mut indices = BTreeSet::new();
        for raw in rows {
            let order = raw["order"].as_array()?;
            let exit_index = number(raw, "exitIndex")?;
            let exit_id = number(raw, "exitId")?;
            let outer_active = number(raw, "outerActive")?;
            let outer_current = number(raw, "outerCurrent")?;
            if order.is_empty()
                || order.len() > FIELD_LIMIT
                || outer_active == 0
                || !fields.iter().any(|field| {
                    field.scope_exit && field.layout.index == exit_index && field.layout.id == exit_id
                })
                || !fields.iter().any(|field| {
                    field.program.is_none()
                        && !field.scope_exit
                        && field.layout.index == outer_active
                        && field.layout.id == outer_current
                })
                || scopes
                    .last()
                    .is_some_and(|scope| !scope.indices.contains(&outer_active))
                || !indices.insert(exit_index)
            {
                return None;
            }
            let order = order
                .iter()
                .map(|value| usize::try_from(value.as_u64()?).ok())
                .collect::<Option<Vec<_>>>()?;
            if order[0] == 0
                || *order.last()? >= exit_index
                || order.windows(2).any(|pair| pair[0] >= pair[1])
                || order.iter().any(|&index| !indices.insert(index))
            {
                return None;
            }
            scopes.push(Scope {
                indices: order,
                exit_index,
                exit_id,
                outer_active,
                raw,
            });
        }
        if scopes
            .last()
            .is_some_and(|scope| !scope.indices.contains(&active))
            || fields.iter().any(|field| {
                field.scope_exit
                    != scopes
                        .iter()
                        .any(|scope| scope.exit_index == field.layout.index)
            })
        {
            return None;
        }
        Some(scopes)
    }

    // Direction zero validates scoped metadata plus the selected field.
    // Forward past the last child returns to the specific outer mirror that
    // owned the completion. Retired stops are skipped within the active scope.
    pub(crate) fn step(
        source: Option<&Snapshot>,
        state: &[u8],
        from: usize,
        to: usize,
        direction: i32,
    ) -> Option<Vec<u8>> {
        if state.len() > METADATA_BUDGET || ![-1, 0, 1].contains(&direction) || from > to {
            return None;
        }
        let raw: Value = serde_json::from_slice(state).ok()?;
        let active = usize::try_from(raw["active"].as_u64()?).ok()?;
        let fields = read(&serde_json::to_vec(&raw["fields"]).ok()?)?;
        if !fields.iter().any(|field| {
            field.program.is_none()
                && !field.scope_exit
                && field.layout.index == active
                && field.layout.from <= from
                && to <= field.layout.to
        }) || source.is_some_and(|source| cut(source, from).is_none() || cut(source, to).is_none())
        {
            return None;
        }
        let mut scopes = scopes(raw["scopes"].as_array()?, &fields, active)?;
        if direction == 0 {
            return serde_json::to_vec(&raw).ok();
        }
        let scope = scopes.last()?;
        let candidates = fields.iter().filter(|field| {
            field.program.is_none() && !field.scope_exit && scope.indices.contains(&field.layout.index)
        });
        let next = if direction < 0 {
            candidates
                .filter(|field| field.layout.index < active)
                .max_by_key(|field| (field.layout.index, std::cmp::Reverse(field.layout.from)))
        } else {
            candidates
                .filter(|field| field.layout.index > active)
                .min_by_key(|field| field.layout.index)
        };
        let (anchor, caret, active, fields) = if let Some(next) = next {
            (next.layout.from, next.layout.to, next.layout.index, fields)
        } else if direction > 0 {
            let scope = scopes.pop()?;
            let exit = fields
                .iter()
                .find(|field| field.layout.id == scope.exit_id)?
                .layout
                .from;
            let retained = fields
                .into_iter()
                .filter(|field| {
                    field.layout.index != scope.exit_index
                        && !scope.indices.contains(&field.layout.index)
                })
                .collect();
            (exit, exit, scope.outer_active, retained)
        } else {
            return None;
        };
        if source.is_some_and(|source| cut(source, anchor).is_none() || cut(source, caret).is_none()) {
            return None;
        }
        let rows = scopes
            .into_iter()
            .map(|scope| scope.raw)
            .collect::<Vec<_>>();
        serde_json::to_vec(&json!({
            "anchor": anchor, "caret": caret, "active": active, "scopes": rows,
            "fields": fields.into_iter().map(write_field).collect::<Vec<_>>(),
        }))
        .ok()
    }

}
</editor:copy>

<editor:copy id="editor-linked-field-plan-test">
#[cfg(test)]
mod tests {
    use super::*;

    fn field(from: usize, to: usize, index: usize) -> FlatField {
        FlatField { from, to, index }
    }

    fn plan_flat(
        source: &Snapshot,
        fields: &[FlatField],
        active: usize,
        range: Range<usize>,
        text: &str,
    ) -> Option<LinkedPlan> {
        let fields: Vec<_> = fields
            .iter()
            .enumerate()
            .map(|(ordinal, field)| field.with_identity(ordinal + 1))
            .collect();
        plan(source, &fields, active, range, text)
    }

    #[test]
    fn linked_edit_rebases_the_caret_and_following_fields() {
        let source = Buffer::new("😀foo(foo) then").snapshot();
        let fields = [
            field(2, 5, 1),
            field(6, 9, 1),
            field(11, 15, 2),
            field(15, 15, 0),
        ];
        let result = plan_flat(&source, &fields, 1, 6..9, "猫").unwrap();
        assert_eq!(
            result.edits,
            [
                LinkedReplacement {
                    from: 2,
                    to: 5,
                    copies: 1
                },
                LinkedReplacement {
                    from: 6,
                    to: 9,
                    copies: 1
                }
            ]
        );
        assert_eq!(
            result
                .fields
                .into_iter()
                .map(FlatField::from)
                .collect::<Vec<_>>(),
            [
                field(2, 3, 1),
                field(4, 5, 1),
                field(7, 11, 2),
                field(11, 11, 0)
            ]
        );
        assert_eq!(result.caret, 5);
    }

    #[test]
    fn coincident_empty_fields_share_one_edit_in_declaration_order() {
        let source = Buffer::new("()").snapshot();
        let fields = [
            field(1, 1, 1),
            field(1, 1, 1),
            field(1, 1, 2),
            field(2, 2, 0),
        ];
        let result = plan_flat(&source, &fields, 1, 1..1, "🧪").unwrap();
        assert_eq!(
            result.edits,
            [LinkedReplacement {
                from: 1,
                to: 1,
                copies: 2
            }]
        );
        assert_eq!(
            result
                .fields
                .into_iter()
                .map(FlatField::from)
                .collect::<Vec<_>>(),
            [
                field(1, 3, 1),
                field(3, 5, 1),
                field(5, 5, 2),
                field(6, 6, 0)
            ]
        );
        assert_eq!(result.caret, 3);
    }

    #[test]
    fn linked_edit_refuses_stale_mirrors_and_split_boundaries() {
        let source = Buffer::new("😀fox").snapshot();
        assert!(plan_flat(&source, &[field(1, 2, 1), field(5, 5, 0)], 1, 1..2, "x").is_none());
        assert!(
            plan_flat(
                &source,
                &[field(2, 3, 1), field(3, 4, 1), field(5, 5, 0)],
                1,
                2..3,
                ""
            )
            .is_none()
        );
        let source = Buffer::new("x\ny").snapshot();
        assert!(plan_flat(&source, &[field(0, 1, 1), field(1, 1, 0)], 1, 0..1, "\r").is_none());
    }

    fn nested(from: usize, to: usize, index: usize, id: usize, parent: usize) -> LinkedField {
        LinkedField {
            from,
            to,
            index,
            id,
            parent,
        }
    }

    #[test]
    fn nested_children_extend_both_parents_and_retire_after_parent_replacement() {
        let source = Buffer::new("foo bar = foo bar").snapshot();
        let fields = [
            nested(0, 7, 1, 1, 0),
            nested(4, 7, 2, 2, 1),
            nested(10, 17, 1, 3, 0),
            nested(14, 17, 2, 4, 3),
            nested(16, 16, 0, 5, 4),
        ];
        let child = plan(&source, &fields, 2, 4..7, "猫").unwrap();
        assert_eq!(
            child.fields,
            [
                nested(0, 5, 1, 1, 0),
                nested(4, 5, 2, 2, 1),
                nested(8, 13, 1, 3, 0),
                nested(12, 13, 2, 4, 3),
                nested(13, 13, 0, 5, 4),
            ]
        );
        assert_eq!(child.caret, 5);
        assert_eq!(child.edits.len(), 2);

        let updated = Buffer::new("foo 猫 = foo 猫").snapshot();
        let parent = plan(&updated, &child.fields, 1, 0..5, "x").unwrap();
        assert_eq!(
            parent.fields,
            [
                nested(0, 1, 1, 1, 0),
                nested(4, 5, 1, 3, 0),
                nested(5, 5, 0, 5, 3)
            ]
        );
        assert_eq!(parent.caret, 1);
    }

    #[test]
    fn nested_empty_field_stays_inside_its_parent_beside_a_sibling() {
        let source = Buffer::new("()").snapshot();
        let fields = [
            nested(1, 1, 2, 2, 1),
            nested(1, 1, 1, 1, 0),
            nested(1, 1, 3, 3, 0),
            nested(2, 2, 0, 4, 0),
        ];
        let child = plan(&source, &fields, 2, 1..1, "🐝").unwrap();
        assert_eq!(
            child.fields,
            [
                nested(1, 3, 2, 2, 1),
                nested(1, 3, 1, 1, 0),
                nested(3, 3, 3, 3, 0),
                nested(4, 4, 0, 4, 0),
            ]
        );
        let mut invalid = fields;
        invalid[1].parent = 2;
        assert!(!fields_valid(&source, &invalid));
        invalid[1].parent = 0;
        invalid[0].parent = 99;
        assert!(!fields_valid(&source, &invalid));
    }

    #[cfg(feature = "ffi")]
    #[test]
    fn computed_linked_fields_match_shared_input_and_dependency_cases() {
        use serde_json::Value;
        let vectors: Value = serde_json::from_str(include_str!(
            "../../../apps/simple-contract/snippet-derived-cases.json"
        ))
        .unwrap();
        let position = |value: &Value| value.as_u64().unwrap() as usize;
        for case in vectors["cases"].as_array().unwrap() {
            let name = case["name"].as_str().unwrap();
            let steps = case["steps"].as_array().unwrap();
            // Native admission for accepting another completion while a linked
            // session is active is outside the source-edit planner.
            if steps
                .iter()
                .any(|step| matches!(step["action"].as_str(), Some("nest" | "complete")))
            {
                continue;
            }
            let mut rows = case["fields"].as_array().unwrap().clone();
            for row in &mut rows {
                row["id"] = (position(&row["id"]) + 1).into();
                row["parent"] = row["parent"].as_u64().map_or(0, |parent| parent + 1).into();
                if let Some(program) = row["transform"].as_str() {
                    row["transform"] = vectors["programs"][program].clone();
                }
            }
            let mut fields = computed::read(&serde_json::to_vec(&rows).unwrap()).unwrap();
            let initial = case["source"].as_str().unwrap();
            let mut source = Buffer::new(initial);
            let valid = computed::valid(&source.snapshot(), &fields);
            assert_eq!(valid, case["invalidBegin"] != true, "{name}");
            if !valid {
                continue;
            }
            let mut active = rows
                .iter()
                .filter(|row| row["transform"].is_null())
                .map(|row| position(&row["index"]))
                .filter(|&index| index != 0)
                .min()
                .unwrap();
            for step in steps {
                match step["action"].as_str().unwrap() {
                    "next" => continue,
                    "select" => {
                        active = position(&step["index"]);
                        continue;
                    }
                    "edit" => {}
                    action => panic!("{name}: unexpected action {action}"),
                }
                let range = position(&step["from"])..position(&step["to"]);
                let current = step["currentSource"]
                    .as_str()
                    .map_or_else(|| source.snapshot(), |text| Buffer::new(text).snapshot());
                let result = computed::plan(
                    &current,
                    &fields,
                    active,
                    range,
                    step["text"].as_str().unwrap(),
                );
                if step["refuse"] == true {
                    assert!(result.is_none(), "{name}");
                    continue;
                }
                let result: Value =
                    serde_json::from_slice(&result.unwrap_or_else(|| panic!("{name}: no plan")))
                        .unwrap();
                let base = source.snapshot();
                let edits = result["edits"].as_array().unwrap().iter().map(|edit| {
                    (
                        cut(&base, position(&edit["from"])).unwrap()
                            ..cut(&base, position(&edit["to"])).unwrap(),
                        edit["text"].as_str().unwrap(),
                    )
                });
                source.replace_many(&base, edits).unwrap();
                let after = source.snapshot();
                let actual = after
                    .chunks(0..after.len_bytes())
                    .unwrap()
                    .collect::<String>();
                assert_eq!(Some(actual.as_str()), step["after"].as_str(), "{name}");
                assert_eq!(result["caret"], step["selection"]["to"], "{name}");
                if let Some(indices) = step["indices"].as_array() {
                    let actual: Vec<_> = result["fields"]
                        .as_array()
                        .unwrap()
                        .iter()
                        .map(|row| &row["index"])
                        .collect();
                    assert_eq!(actual, indices.iter().collect::<Vec<_>>(), "{name}");
                }
                fields = computed::read(&serde_json::to_vec(&result["fields"]).unwrap()).unwrap();
            }
        }
    }


    // The exit belongs to the outer mirror where the inner completion was
    // accepted, even if traversal subsequently selected an earlier mirror.
    #[cfg(feature = "ffi")]
    #[test]
    fn linked_field_scope_exit_restores_the_origin_mirror() {
        use serde_json::{Value, json};
        let source = Buffer::new("f(x,y) f(x,y) q").snapshot();
        let field = |from, to, index, id, parent, exit| json!({
            "from": from, "to": to, "index": index, "id": id, "parent": parent, "scopeExit": exit,
        });
        let mut state = json!({
            "active": 3,
            "fields": [
                field(0, 6, 1, 1, 0, false), field(2, 3, 3, 2, 1, false),
                field(4, 5, 4, 3, 1, false), field(6, 6, 5, 4, 1, true),
                field(7, 13, 1, 5, 0, false), field(9, 10, 3, 6, 5, false),
                field(11, 12, 4, 7, 5, false), field(13, 13, 5, 8, 5, true),
                field(14, 15, 2, 9, 0, false), field(15, 15, 0, 10, 0, false),
            ],
            "scopes": [{"order": [3,4], "exitIndex": 5, "exitId": 8, "outerActive": 1, "outerCurrent": 5}],
        });
        let step = |state: &Value, from, to, direction| {
            let input = serde_json::to_vec(state).unwrap();
            computed::step(Some(&source), &input, from, to, direction)
                .map(|result| serde_json::from_slice::<Value>(&result).unwrap())
        };
        assert!(step(&state, 9, 10, 0).is_some());
        assert!(step(&state, 9, 10, -1).is_none());
        let next = step(&state, 9, 10, 1).unwrap();
        assert_eq!((&next["active"], &next["anchor"], &next["caret"]), (&json!(4), &json!(4), &json!(5)));
        let exited = step(&next, 4, 5, 1).unwrap();
        assert_eq!((&exited["active"], &exited["anchor"], &exited["caret"]), (&json!(1), &json!(13), &json!(13)));
        assert_eq!(exited["fields"].as_array().unwrap().len(), 4);
        assert_eq!(exited["scopes"], json!([]));
        state["scopes"][0]["exitId"] = 6.into();
        assert!(step(&state, 9, 10, 0).is_none());
    }

}
</editor:copy>

<editor:file path="crates/hick-editor/src/linked_fields.rs"><editor:paste select="#editor-linked-field-plan"/><editor:paste select="#editor-computed-field-plan"/><editor:paste select="#editor-linked-field-plan-test"/></editor:file>

<editor:copy id="editor-buffer-snapshots">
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
</editor:copy>

## Apply a range edit only to the source it describes

A layout hit test, a table-cell commit and an analysis result can all outlive
the frame that requested them. AppKit also uses a derived snapshot to display
composition without publishing it as source. The buffer checks snapshot identity before
accepting an edit. Identity also distinguishes two documents with the same text.
Validate both endpoints before changing the tree, then share the untouched rope
nodes with the previous revision. Return both affected ranges so a host can
invalidate intersecting layout and map its view state across the edit.
For a grouped edit, validate every endpoint against the same snapshot before
cloning the rope. Applying the ranges in reverse keeps their original offsets
valid and publishes one revision for the entire group.
Restoring saved text for undo also requires the current revision. Publish
fresh identity while sharing the saved rope's tree so an older layout or
write cannot become current again when undo restores identical bytes.

<editor:copy id="editor-buffer-replacements">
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
</editor:copy>

## Exercise the host-facing boundaries

A fixture with an emoji, combining mark and CRLF catches offset mismatches.
Retaining an old snapshot proves that edits leave a background reader's text
intact. Reading near the tail of a long logical line exercises the same bounded
byte path a host can use before it knows where that line wraps. An undo to
the original bytes must still refuse writes from both old revisions.

<editor:copy id="editor-buffer-coordinate-tests">
use hick_editor::{Buffer, Change, EditError, Snapshot};

fn read(snapshot: &Snapshot, bytes: std::ops::Range<usize>) -> String {
    snapshot.chunks(bytes).unwrap().collect()
}

#[test]
fn direct_change_ranges_reconstruct_every_scalar_aligned_replacement() {
    for source in ["", "a", "α🐝\r\nend", "e\u{301}\0\rX\n"] {
        let boundaries: Vec<_> = source.char_indices().map(|(at, _)| at)
            .chain(std::iter::once(source.len())).collect();
        for &start in &boundaries {
            for &end in boundaries.iter().filter(|&&at| at >= start) {
                for replacement in ["", "x", "👝e\u{301}", "\r\n", "\0"] {
                    let mut buffer = Buffer::new(source);
                    let before = buffer.snapshot();
                    buffer.replace(&before, start..end, replacement).unwrap();
                    let after = buffer.snapshot();
                    if start == end && replacement.is_empty() {
                        assert!(after.same_revision(&before));
                        continue;
                    }
                    let change = after.change_from(&before).unwrap();
                    let rebuilt = format!("{}{}{}", read(&before, 0..change.before.start),
                        read(&after, change.after.clone()), read(&before, change.before.end..before.len_bytes()));
                    assert_eq!(rebuilt, read(&after, 0..after.len_bytes()));
                    assert_eq!(change.before, start..end);
                    assert_eq!(read(&after, change.after.clone()), replacement);
                    let inverse = Change { before: change.after.clone(), after: change.before.clone() };
                    for _ in 0..3 {
                        let current = buffer.snapshot();
                        buffer.restore(&current, &before).unwrap();
                        let undone = buffer.snapshot();
                        assert_eq!(undone.change_from(&current), Some(&inverse));
                        assert!(!undone.same_revision(&before));
                        assert!(undone.same_text(&before));
                        buffer.restore(&undone, &after).unwrap();
                        let redone = buffer.snapshot();
                        assert_eq!(redone.change_from(&undone), Some(change));
                        assert!(redone.same_text(&after));
                        assert!(!redone.same_revision(&after));
                    }
                }
            }
        }
    }
}

#[test]
fn direct_change_restore_receipts_follow_adjacent_history_without_reactivating_revisions() {
    let mut buffer = Buffer::new("α🐝\r\n");
    let a = buffer.snapshot();
    buffer.replace(&a, 2..6, "x").unwrap();
    let b = buffer.snapshot();
    buffer.replace(&b, 0..2, "e\u{301}").unwrap();
    let c = buffer.snapshot();
    for saved in [&b, &a, &b, &c, &b, &a] {
        let previous = buffer.snapshot();
        buffer.restore(&previous, saved).unwrap();
        let current = buffer.snapshot();
        let change = current.change_from(&previous).unwrap();
        assert_eq!(format!("{}{}{}", read(&previous, 0..change.before.start),
            read(&current, change.after.clone()), read(&previous, change.before.end..previous.len_bytes())),
            read(saved, 0..saved.len_bytes()));
        assert!(!current.same_revision(saved));
        assert_eq!(buffer.replace(&previous, 0..0, "stale"), Err(EditError::StaleSnapshot));
    }
    let previous = buffer.snapshot();
    buffer.restore(&previous, &c).unwrap(); // Skip B: no arbitrary-history search.
    assert!(buffer.snapshot().change_from(&previous).is_none());
    let previous = buffer.snapshot();
    buffer.restore(&previous, &c).unwrap(); // Known same text, fresh source revision.
    let same = buffer.snapshot();
    assert_eq!(same.change_from(&previous), Some(&Change { before: 0..0, after: 0..0 }));
    assert!(!same.same_revision(&previous));
    let unrelated = Buffer::new(&read(&same, 0..same.len_bytes())).snapshot();
    buffer.restore(&same, &unrelated).unwrap();
    assert!(buffer.snapshot().change_from(&same).is_none());
    let base = buffer.snapshot();
    buffer.replace_many(&base, [(0..0, "start"), (base.len_bytes()..base.len_bytes(), "end")]).unwrap();
    let batch = buffer.snapshot();
    buffer.restore(&batch, &base).unwrap();
    assert!(buffer.snapshot().change_from(&batch).is_none());
}

#[test]
fn direct_change_receipts_require_the_exact_predecessor() {
    let mut buffer = Buffer::new("α🐝\r\nend");
    let base = buffer.snapshot();
    let equal = Buffer::new("α🐝\r\nend").snapshot();
    assert!(base.change_from(&base).is_none());
    assert!(buffer.replace(&base, 3..6, "x").is_err());
    assert!(buffer.snapshot().same_revision(&base));
    let ranges = buffer.replace(&base, 2..6, "👝e\u{301}").unwrap();
    let edited = buffer.snapshot();
    assert_eq!(edited.change_from(&base), Some(&ranges));
    assert_eq!(edited.change_from(&base.clone()), Some(&ranges));
    assert!(edited.change_from(&equal).is_none());
    assert!(edited.change_from(&edited).is_none());
    let change = edited.change_from(&base).unwrap();
    assert_eq!(read(&base, change.before.clone()), "🐝");
    assert_eq!(read(&edited, change.after.clone()), "👝e\u{301}");
    buffer.replace(&edited, edited.len_bytes()..edited.len_bytes(), "!").unwrap();
    let next = buffer.snapshot();
    assert!(next.change_from(&base).is_none());
    assert!(next.change_from(&edited).is_some());
    buffer.restore(&next, &edited).unwrap();
    let restored = buffer.snapshot();
    assert!(restored.same_text(&edited));
    assert!(restored.change_from(&edited).is_none());
    assert_eq!(restored.change_from(&next), Some(&Change { before: edited.len_bytes()..next.len_bytes(), after: edited.len_bytes()..edited.len_bytes() }));
    buffer.replace_many(&restored, [(0..2, "a"), (restored.len_bytes()..restored.len_bytes(), "!")]).unwrap();
    assert!(buffer.snapshot().change_from(&restored).is_none());
}

#[test]
fn direct_change_receipts_cover_empty_deletion_and_identical_replacement() {
    let mut buffer = Buffer::new("x\r\n🐝");
    let base = buffer.snapshot();
    buffer.replace(&base, 0..0, "").unwrap();
    assert!(buffer.snapshot().same_revision(&base));
    let identical = buffer.replace(&base, 3..7, "🐝").unwrap();
    let same = buffer.snapshot();
    assert!(same.same_text(&base));
    assert!(!same.same_revision(&base));
    assert_eq!(same.change_from(&base), Some(&identical));
    let deletion = buffer.replace(&same, 0..same.len_bytes(), "").unwrap();
    let empty = buffer.snapshot();
    assert_eq!(empty.change_from(&same), Some(&deletion));
    assert_eq!(deletion.after, 0..0);
    let insertion = buffer.replace(&empty, 0..0, "🐝\r\n").unwrap();
    assert_eq!(buffer.snapshot().change_from(&empty), Some(&insertion));
}

#[test]
fn restored_text_does_not_reactivate_old_revisions() {
    let mut buffer = Buffer::new("😀\r\n");
    let original = buffer.snapshot();
    buffer.replace(&original, 0..4, "abc").unwrap();
    let edited = buffer.snapshot();
    assert_eq!(
        buffer.restore(&original, &original),
        Err(EditError::StaleSnapshot)
    );
    buffer.restore(&edited, &original).unwrap();
    let restored = buffer.snapshot();
    assert!(restored.same_text(&original));
    assert!(!restored.same_revision(&original));
    assert_eq!(
        buffer.replace(&original, 0..4, "stale"),
        Err(EditError::StaleSnapshot)
    );
    assert_eq!(buffer.restore(&edited, &edited), Err(EditError::StaleSnapshot));
    buffer.restore(&restored, &edited).unwrap();
    assert!(buffer.snapshot().same_text(&edited));
}

#[test]
fn source_and_host_offsets_agree_on_unicode_boundaries() {
    let buffer = Buffer::new("a😀e\u{301}\r\nsecond\n");
    let source = buffer.snapshot();

    assert_eq!(source.byte_to_utf16(5), Some(3));
    assert_eq!(source.utf16_to_byte(3), Some(5));
    assert_eq!(source.utf16_to_byte(2), None);
    assert_eq!(source.byte_to_utf16(3), None);
    assert_eq!(
        source.utf16_to_byte(source.len_utf16()),
        Some(source.len_bytes())
    );
    assert!(source.chunks(2..5).is_none());
    assert_eq!(source.line_count(), 3);
    assert_eq!(
        read(&source, source.line_bytes(0..1).unwrap()),
        "a😀e\u{301}\r\n"
    );
    assert_eq!(read(&source, source.line_bytes(1..3).unwrap()), "second\n");
    assert_eq!(
        source.line_bytes(3..3),
        Some(source.len_bytes()..source.len_bytes())
    );
    assert_eq!(source.line_bytes(3..4), None);
}

#[test]
fn edits_are_atomic_and_scoped_to_their_snapshot() {
    let mut buffer = Buffer::new("a😀z");
    let original = buffer.snapshot();
    let same_text_elsewhere = Buffer::new("a😀z").snapshot();

    assert_eq!(
        buffer.replace(&original, 1..3, ""),
        Err(EditError::InvalidRange)
    );
    assert!(buffer.is_current(&original));
    assert_eq!(
        buffer.replace(&same_text_elsewhere, 1..5, ""),
        Err(EditError::StaleSnapshot),
    );
    assert_eq!(
        buffer.replace(&original, 1..5, "é"),
        Ok(Change {
            before: 1..5,
            after: 1..3
        }),
    );
    let edited = buffer.snapshot();
    assert_eq!(read(&original, 0..original.len_bytes()), "a😀z");
    assert_eq!(read(&edited, 0..edited.len_bytes()), "aéz");
    assert_eq!(
        buffer.replace(&original, 1..5, ""),
        Err(EditError::StaleSnapshot)
    );
    assert!(buffer.is_current(&edited));
}

#[test]
fn exact_literal_search_reports_scalar_ranges_and_can_stop() {
    let prefix = "x".repeat(6_000);
    let source = Buffer::new(&format!("{prefix}🐝a\r\n🐝a\r\naaaaa")).snapshot();
    let from = prefix.len();
    let mut ranges = Vec::new();
    assert_eq!(source.visit_literal_matches_utf16(1..source.len_utf16(), "🐝a\r\n", |range| {
        ranges.push(range);
        true
    }), Some(()));
    assert_eq!(ranges, [from..from + 5, from + 5..from + 10]);
    assert_eq!(source.visit_literal_matches_utf16(from + 1..source.len_utf16(), "a", |_| true), None);
    assert_eq!(source.visit_literal_matches_utf16(0..source.len_utf16(), "", |_| true), None);
    let mut overlapping = Vec::new();
    assert_eq!(source.visit_literal_matches_utf16(from + 10..source.len_utf16(), "aa", |range| {
        overlapping.push(range);
        overlapping.len() < 2
    }), Some(()));
    assert_eq!(overlapping, [from + 10..from + 12, from + 12..from + 14]);
    let mut visited = 0;
    source.visit_literal_matches_utf16(from + 10..source.len_utf16(), "a", |_| {
        visited += 1;
        false
    }).unwrap();
    assert_eq!(visited, 1);
}

#[test]
fn exact_literal_search_stitches_large_unicode_ranges() {
    let source = Buffer::new(&"é🐝\r\n".repeat(48_001)).snapshot();
    let mut matches = 0;
    source
        .visit_literal_matches_utf16(5..source.len_utf16(), "é🐝\r\né🐝", |range| {
            let start = 5 + matches * 10;
            assert_eq!(range, start..start + 8);
            matches += 1;
            true
        })
        .unwrap();
    assert_eq!(matches, 24_000);
}

#[test]
fn exact_literal_search_accepts_queries_larger_than_a_window() {
    let query = "🐝".repeat(40_000) + "é";
    let text = "α".repeat(90_001) + &query + "\r\n" + &query;
    let source = Buffer::new(&text).snapshot();
    let width = query.encode_utf16().count();
    let mut matches = Vec::new();
    source
        .visit_literal_matches_utf16(1..source.len_utf16(), &query, |range| {
            matches.push(range);
            true
        })
        .unwrap();
    let start = 90_001;
    assert_eq!(
        matches,
        [start..start + width, start + width + 2..start + 2 * width + 2]
    );
}

#[test]
fn equality_remains_exact_after_editing_a_distant_chunk() {
    let body = "row 🐝\r\n".repeat(1000);
    let original = format!("A{body}é");
    let mut buffer = Buffer::new(&original);
    let base = buffer.snapshot();
    let tail = original.len() - "é".len()..original.len();
    buffer.replace_many(&base, [(tail.clone(), "ab")]).unwrap();
    let edited = buffer.snapshot();

    assert!(!edited.matches_bytes(original.as_bytes()));
    assert!(!edited.same_text(&base));
    assert!(!base.same_text(&edited));

    let independently_changed = format!("B{body}ab");
    assert!(!edited.matches_bytes(independently_changed.as_bytes()));
    assert!(!edited.same_text(&Buffer::new(&independently_changed).snapshot()));

    buffer.replace(&edited, tail, "é").unwrap();
    let restored = buffer.snapshot();
    assert!(restored.matches_bytes(original.as_bytes()));
    assert!(restored.same_text(&base));
    assert!(!restored.same_revision(&base));

    let split = original.find('🐝').unwrap();
    let mut rejoined = Buffer::new("");
    for part in [&original[..split], &original[split..]] {
        let current = rejoined.snapshot();
        let end = current.len_bytes();
        rejoined.replace(&current, end..end, part).unwrap();
    }
    let rejoined = rejoined.snapshot();
    assert!(base.same_text(&rejoined));
    assert!(rejoined.same_text(&base));
    assert!(!rejoined.same_revision(&base));

    buffer.replace(&restored, 0..original.len(), "").unwrap();
    let cleared = buffer.snapshot();
    assert!(cleared.matches_bytes(b""));
    assert!(cleared.same_text(&Buffer::new("").snapshot()));
}

#[test]
fn grouped_replacements_publish_once_and_leave_invalid_batches_unapplied() {
    let original = "A🐝\r\nkeep\r\n🐾B";
    let mut buffer = Buffer::new(original);
    let base = buffer.snapshot();
    let first = original.find('🐝').unwrap();
    let last = original.find('🐾').unwrap();
    assert_eq!(
        buffer.replace_many(&base, [(first..first + 4, "!"), (last + 1..last + 4, "?")]),
        Err(EditError::InvalidRange)
    );
    assert_eq!(
        buffer.replace_many(&base, [(first..last, "!"), (first..first + 4, "?")]),
        Err(EditError::InvalidRange)
    );
    assert!(buffer.is_current(&base));
    buffer
        .replace_many(&base, [(first..first + 4, "é"), (last..last + 4, "")])
        .unwrap();
    let changed = buffer.snapshot();
    assert_eq!(read(&changed, 0..changed.len_bytes()), "Aé\r\nkeep\r\nB");
    assert_eq!(read(&base, 0..base.len_bytes()), original);
    assert_eq!(
        buffer.replace_many(&base, [(first..first + 4, "!")]),
        Err(EditError::StaleSnapshot)
    );
    assert!(buffer.is_current(&changed));

    let mut adjacent = Buffer::new("ab");
    let base = adjacent.snapshot();
    adjacent
        .replace_many(&base, [(0..1, ""), (1..2, "")])
        .unwrap();
    let empty = adjacent.snapshot();
    adjacent
        .replace_many(&empty, [(0..0, "a"), (0..0, "b")])
        .unwrap();
    assert_eq!(read(&adjacent.snapshot(), 0..2), "ab");
}

#[test]
fn a_small_window_can_be_read_and_edited_inside_a_long_line() {
    let mut text = "x".repeat(4 * 1024 * 1024);
    text.push_str("😀tail");
    let mut buffer = Buffer::from_reader(text.as_bytes()).unwrap();
    let original = buffer.snapshot();
    let tail = original.len_bytes() - 8;

    assert_eq!(original.line_count(), 1);
    assert_eq!(read(&original, tail..original.len_bytes()), "😀tail");
    buffer.replace(&original, tail..tail + 4, "✔").unwrap();
    let edited = buffer.snapshot();
    assert_eq!(read(&edited, tail..edited.len_bytes()), "✔tail");
    assert_eq!(original.line_bytes(0..1), Some(0..text.len()));
}
</editor:copy>

## Measure core work on representative file shapes

Run the release workload from the repository root with
`cargo run --release --locked -p hick-editor --example workloads`. It reads the
Blazor demo README directly and repeats that same mix to stress the index.
The unwrapped-line workload exercises local edits near the end of a large line.
A separate sample compares a same-size change at the end of the repeated demo
with its saved bytes and previous snapshot. Then time a byte-identical inverse
edit against both forms of the saved text. The inverse path checks equality
without assuming that the edit returned the original revision handle.
Each sample locates a UTF-16 caret, inserts a character, reads up to 4 KiB around
the edit and removes the insertion. The reported open and edit timings isolate
the text engine. Native first paint, wrapping, scrolling, input latency and
literate projections need measurements in a mounted host.

Pass `-- --search-only` to time exact search without mounting a native control.
Compare an immediate match with a distant match on a single 100 MB line,
a distant match after a million short lines, and a search that returns
10,000 UTF-16 ranges. The fixture is already in the rope when timing starts.

<editor:copy id="editor-buffer-workloads">
use hick_editor::{Buffer, Snapshot};
use std::{hint::black_box, time::Instant};

const DEMO: &str = include_str!("../../../examples/projects/blazor-todos/README.md");
const SAMPLE_COUNT: usize = 2_000;

fn main() {
    if std::env::args().nth(1).as_deref() == Some("--search-only") {
        search_workloads();
        return;
    }
    run("blazor", DEMO);
    let repeated = DEMO.repeat(128);
    run("blazor × 128", &repeated);
    compare_tail_edit(&repeated);
    run("single 32 MiB line", &"x".repeat(32 * 1024 * 1024));
}

fn search_workloads() {
    {
        let mut text = "opening-marker ".to_string();
        text.push_str(&"café 🐝".repeat(10_000_000));
        text.push_str(" terminal-marker");
        let source = Buffer::new(&text).snapshot();
        drop(text);
        measure_search("single 100 MB line, first match", &source, "opening-marker", 25, 1, Some(0));
        let tail = source.len_utf16() - "terminal-marker".len();
        measure_search("single 100 MB line, tail match", &source, "terminal-marker", 15, 1, Some(tail));
    }
    {
        let mut text = "row café 🐝\r\n".repeat(1_000_000);
        text.push_str("terminal-marker");
        let source = Buffer::new(&text).snapshot();
        drop(text);
        assert_eq!(source.line_count(), 1_000_001);
        let tail = source.len_utf16() - "terminal-marker".len();
        measure_search("million CRLF lines, tail match", &source, "terminal-marker", 25, 1, Some(tail));
    }
    let source = Buffer::new(&"🐝é identifier,".repeat(10_000)).snapshot();
    measure_search("dense Unicode matches", &source, "identifier", 100, 10_000, None);
}

fn measure_search(
    name: &str,
    source: &Snapshot,
    query: &str,
    samples: usize,
    expected_count: usize,
    stop_at: Option<usize>,
) {
    let mut times = Vec::with_capacity(samples);
    for _ in 0..samples {
        let mut count = 0;
        let begin = Instant::now();
        source
            .visit_literal_matches_utf16(0..source.len_utf16(), black_box(query), |range| {
                count += 1;
                if let Some(offset) = stop_at {
                    assert_eq!(range, offset..offset + query.len());
                    return false;
                }
                black_box(range);
                true
            })
            .unwrap();
        times.push(begin.elapsed());
        assert_eq!(count, expected_count);
    }
    times.sort_unstable();
    println!(
        "{name}: {} bytes, {} matches, p50 {:.3} ms, p95 {:.3} ms",
        source.len_bytes(),
        expected_count,
        times[samples / 2].as_secs_f64() * 1000.0,
        times[samples * 95 / 100].as_secs_f64() * 1000.0,
    );
}

fn compare_tail_edit(text: &str) {
    let mut buffer = Buffer::new(text);
    let baseline = buffer.snapshot();
    let offset = text.bytes().rposition(|byte| byte.is_ascii()).unwrap();
    let replacement = if text.as_bytes()[offset] == b'X' {
        "Y"
    } else {
        "X"
    };
    buffer
        .replace(&baseline, offset..offset + 1, replacement)
        .unwrap();
    let edited = buffer.snapshot();
    let samples = 200;
    let start = Instant::now();
    for _ in 0..samples {
        assert!(!black_box(&edited).matches_bytes(black_box(text.as_bytes())));
        assert!(!black_box(&edited).same_text(black_box(&baseline)));
    }
    println!(
        "blazor × 128: tail edit against saved bytes and previous snapshot {:.2} µs per pair",
        start.elapsed().as_secs_f64() * 1_000_000.0 / f64::from(samples)
    );

    buffer
        .replace(&edited, offset..offset + 1, &text[offset..offset + 1])
        .unwrap();
    let undone = buffer.snapshot();
    assert!(!undone.same_revision(&baseline));
    let start = Instant::now();
    for _ in 0..samples {
        assert!(black_box(&undone).matches_bytes(black_box(text.as_bytes())));
    }
    let contiguous = start.elapsed();
    let start = Instant::now();
    for _ in 0..samples {
        assert!(black_box(&undone).same_text(black_box(&baseline)));
    }
    println!(
        "blazor × 128: undo equality against contiguous bytes {:.2} µs, retained snapshot {:.2} µs",
        contiguous.as_secs_f64() * 1_000_000.0 / f64::from(samples),
        start.elapsed().as_secs_f64() * 1_000_000.0 / f64::from(samples),
    );
}

fn run(name: &str, text: &str) {
    let start = Instant::now();
    let mut buffer = Buffer::new(black_box(text));
    let open = start.elapsed();
    let source = buffer.snapshot();
    let mut samples = Vec::with_capacity(SAMPLE_COUNT);
    for index in 0..SAMPLE_COUNT {
        let start = Instant::now();
        let current = buffer.snapshot();
        let mut offset = current.len_utf16() * (index + 1) / SAMPLE_COUNT;
        let caret = loop {
            if let Some(byte) = current.utf16_to_byte(offset) {
                break byte;
            }
            offset -= 1;
        };
        let edit = buffer.replace(&current, caret..caret, "é").unwrap();
        let edited = buffer.snapshot();
        let mut end = (caret + 4096).min(edited.len_bytes());
        while edited.byte_to_utf16(end).is_none() {
            end -= 1;
        }
        for chunk in edited.chunks(caret..end).unwrap() {
            black_box(chunk);
        }
        buffer.replace(&edited, edit.after, "").unwrap();
        samples.push(start.elapsed().as_nanos());
    }
    samples.sort_unstable();
    println!(
        "{name}: {} bytes, {} lines, open {:.2} ms, edit/read/undo p50 {:.2} µs, p95 {:.2} µs",
        source.len_bytes(),
        source.line_count(),
        open.as_secs_f64() * 1000.0,
        samples[SAMPLE_COUNT / 2] as f64 / 1000.0,
        samples[SAMPLE_COUNT * 95 / 100] as f64 / 1000.0,
    );
}
</editor:copy>

## Identify prose joins and Markdown tables in a retained revision

The Markdown parser reports soft breaks even inside tight list items, where
it emits no paragraph wrapper. Use the next inline event's source span to
find the end of continuation indentation and quote markers. Return the
following line and its ASCII prefix length so the host can replace the full
join with one display space while keeping source coordinates. Mask Hickory
tags and verbatim bodies at their original byte lengths before parsing.


Parse Markdown on the worker using the same Markdown library used by Hickory's
renderer. Interpret table and cell offsets against the original bytes and emit
UTF-16 positions for native editors. The Hickory structure parser excludes
verbatim element payloads. Tables lacking an independent source row stay in the
text editor. A literal cell can be replaced in place, while cells with markup
or inferred padding remain readable and editable through source.
The same worker can identify standalone display equations. Markdown math
inside a table, a fence, or surrounding prose stays with its source.
Hosts that can measure inline geometry can request inline formulas as well.
Record their exact UTF-16 range including delimiters, and let several
formulas on one authored row retain their independent ranges.

Look for table and math markers directly in the retained chunks before
building the parser's contiguous input. Carry the short suffix needed for
a delimiter that straddles two chunks. A file without these markers needs
neither a full text copy nor a Markdown parse. A one-chunk file with markup
can lend its text directly to the parser.

Markdown previews consult Hickory element ranges to avoid drawing tables or
equations inside verbatim content. Resolve the document's real prefix first.
Without a matching opening marker or a fence, the editor can skip the second
parse even when Markdown contains colons, HTML or C# generic types. For a
document with markup the element scan still leaves prose and code in their
original source slices.

Before the full parse, read only complete rows at the start and stop at a
blank row. Preserve source coordinates by parsing a literal prefix of the
same snapshot. Front matter may change the meaning of the prefix when it
closes, so defer its preview. Provisional tables have their cell write ranges
removed. Controls can display their text while the exact parse establishes
the editable cells.

The native desktop controls need source-coordinate font runs. Parse code and
metadata with the Markdown parser, preserving Hickory payloads as literal
ranges even when they contain text that Markdown would parse as prose.
Return sorted, coalesced UTF-16 ranges from the retained snapshot so each
control paints only the applicable part of its mounted window.

<editor:copy id="editor-markdown-table-index">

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
</editor:copy>

<editor:file path="crates/hick-editor/Cargo.toml"><editor:paste select="#editor-buffer-manifest"/></editor:file>
<editor:file path="crates/hick-editor/src/lib.rs"><editor:paste select="#editor-buffer-snapshots"/><editor:paste select="#editor-buffer-replacements"/><editor:paste select="#editor-markdown-table-index"/></editor:file>
<editor:file path="crates/hick-editor/tests/buffer.rs"><editor:paste select="#editor-buffer-coordinate-tests"/></editor:file>
<editor:file path="crates/hick-editor/examples/workloads.rs"><editor:paste select="#editor-buffer-workloads"/></editor:file>

Continue with the [SwiftUI host and native comparison](macos-host.md).

<editor:include file="macos-host.md" />

Read [how collaborative edits reach the buffer](collaboration.md).

<editor:include file="collaboration.md" />

Follow [how measured blocks enter the viewport](projection.md).

<editor:include file="projection.md" />

Choose [soft breaks for prose and code](wrapping.md).

<editor:include file="wrapping.md" />

Mount the buffer in [a browser textarea window](browser-host.md).

<editor:include file="browser-host.md" />

Embed a native widget with the [Qt Widgets host](qt-host.md).

<editor:include file="qt-host.md" />

Mount a native editor on Android in the [Jetpack Compose host](android-host.md).

<editor:include file="android-host.md" />

Mount the buffer in the [Windows Forms host](windows-host.md).

<editor:include file="windows-host.md" />

Embed the editor in [GTK 4](gtk-host.md).

<editor:include file="gtk-host.md" />
</editor:doc>
