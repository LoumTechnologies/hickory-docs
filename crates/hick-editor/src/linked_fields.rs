use crate::{Buffer, Snapshot};
use std::{collections::HashMap, ops::Range};

pub(crate) const FIELD_LIMIT: usize = 4096;
const TEXT_BUDGET: usize = 1_048_576;

#[repr(C)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) struct LinkedField {
    pub from: usize,
    pub to: usize,
    pub index: usize,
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

pub(crate) fn fields_valid(source: &Snapshot, fields: &[LinkedField]) -> Option<()> {
    if fields.is_empty() || fields.len() > FIELD_LIMIT {
        return None;
    }
    let mut through = 0;
    let mut exit = false;
    let mut text_budget = TEXT_BUDGET;
    let mut mirrors = HashMap::<usize, String>::new();
    for field in fields {
        if field.from < through || field.to < field.from {
            return None;
        }
        through = field.to;
        let start = cut(source, field.from)?;
        let end = cut(source, field.to)?;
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
    (exit && !mirrors.is_empty()).then_some(())
}

pub(crate) fn plan(
    source: &Snapshot,
    fields: &[LinkedField],
    active: usize,
    range: Range<usize>,
    text: &str,
) -> Option<LinkedPlan> {
    fields_valid(source, fields)?;
    if active == 0 || range.start > range.end {
        return None;
    }
    let origin = fields.iter().position(|field| {
        field.index == active && field.from <= range.start && range.end <= field.to
    })?;
    let relative_start = range.start - fields[origin].from;
    let relative_end = range.end - fields[origin].from;
    let copies = fields.iter().filter(|field| field.index == active).count();
    if text.len().checked_mul(copies)? > TEXT_BUDGET {
        return None;
    }
    let text_units = text.encode_utf16().count();
    let difference =
        isize::try_from(text_units).ok()? - isize::try_from(range.end - range.start).ok()?;
    let mut shift = 0isize;
    let mut next = Vec::with_capacity(fields.len());
    let mut edits = Vec::<LinkedReplacement>::with_capacity(copies);
    let mut caret = 0;
    for (position, field) in fields.iter().enumerate() {
        let from = field.from.checked_add_signed(shift)?;
        if field.index == active {
            let start = field.from.checked_add(relative_start)?;
            let stop = field.from.checked_add(relative_end)?;
            if position == origin {
                caret = start.checked_add_signed(shift)?.checked_add(text_units)?;
            }
            if let Some(last) = edits
                .last_mut()
                .filter(|last| start == stop && last.from == start && last.to == stop)
            {
                last.copies += 1;
            } else {
                edits.push(LinkedReplacement {
                    from: start,
                    to: stop,
                    copies: 1,
                });
            }
            shift = shift.checked_add(difference)?;
        }
        let to = field.to.checked_add_signed(shift)?;
        next.push(LinkedField {
            from,
            to,
            index: field.index,
        });
    }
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
    fields_valid(&after, &next)?;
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

    fn field(from: usize, to: usize, index: usize) -> LinkedField {
        LinkedField { from, to, index }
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
        let result = plan(&source, &fields, 1, 6..9, "猫").unwrap();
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
            result.fields,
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
        let result = plan(&source, &fields, 1, 1..1, "🧪").unwrap();
        assert_eq!(
            result.edits,
            [LinkedReplacement {
                from: 1,
                to: 1,
                copies: 2
            }]
        );
        assert_eq!(
            result.fields,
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
        assert!(plan(&source, &[field(1, 2, 1), field(5, 5, 0)], 1, 1..2, "x").is_none());
        assert!(
            plan(
                &source,
                &[field(2, 3, 1), field(3, 4, 1), field(5, 5, 0)],
                1,
                2..3,
                ""
            )
            .is_none()
        );
        let source = Buffer::new("x\ny").snapshot();
        assert!(plan(&source, &[field(0, 1, 1), field(1, 1, 0)], 1, 0..1, "\r").is_none());
    }
}
