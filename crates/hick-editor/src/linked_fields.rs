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

// Siblings occupy disjoint parts of a source range. A child may occupy
// the same range as its parent, even when both are empty.
fn validate(source: &Snapshot, fields: &[LinkedField]) -> Option<Vec<Vec<usize>>> {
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
    let mut mirrors = HashMap::<usize, String>::new();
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
        } else {
            text_budget = text_budget.checked_sub(end - start)?;
            let text: String = source.chunks(start..end)?.collect();
            use std::collections::hash_map::Entry;
            match mirrors.entry(field.index) {
                Entry::Occupied(mirror) if mirror.get() != &text => return None,
                Entry::Vacant(mirror) => {
                    mirror.insert(text);
                }
                _ => {}
            }
        }
    }
    (exit && !mirrors.is_empty()).then_some(ancestry)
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
}
