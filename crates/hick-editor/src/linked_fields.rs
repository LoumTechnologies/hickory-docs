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
