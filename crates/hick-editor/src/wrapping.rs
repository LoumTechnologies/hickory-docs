use std::ops::Range;
use unicode_linebreak::{BreakOpportunity, linebreaks};
use unicode_segmentation::{GraphemeCursor, UnicodeSegmentation};

/// A candidate in UTF-8 bytes relative to the supplied source slice.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Break {
    pub end: usize,
    pub next: usize,
    pub mandatory: bool,
}

pub fn prose_breaks(source: &str) -> impl Iterator<Item = Break> + '_ {
    let mut previous = 0;
    let bytes = source.as_bytes();
    let mut graphemes = source
        .grapheme_indices(true)
        .map(|(byte, _)| byte)
        .peekable();
    linebreaks(source)
        .filter(move |&(next, _)| {
            if next == 0 {
                return false;
            }
            if next == bytes.len() || bytes[next - 1].is_ascii() && bytes[next].is_ascii() {
                return grapheme_boundary(source, next);
            }
            while graphemes.peek().is_some_and(|&byte| byte < next) {
                graphemes.next();
            }
            graphemes.peek() == Some(&next)
        })
        .map(move |(next, opportunity)| {
            let end = previous
                + source[previous..next]
                    .trim_end_matches(|ch| {
                        matches!(
                            ch,
                            ' ' | '\t'
                                | '\r'
                                | '\n'
                                | '\u{0085}'
                                | '\u{2028}'
                                | '\u{2029}'
                                | '\u{000b}'
                                | '\u{000c}'
                        )
                    })
                    .len();
            previous = next;
            Break {
                end: complete_visible_end(source, end, next),
                next,
                mandatory: opportunity == BreakOpportunity::Mandatory,
            }
        })
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct MeasuredBreak {
    pub location: Break,
    pub end_width: u32,
    pub next_width: u32,
    /// Added only when this soft break is chosen. A code host can prefer
    /// separators over less readable breaks such as those near a member access.
    pub penalty: u32,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Strategy {
    FirstFit,
    Balanced,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Options {
    pub width: u32,
    pub continuation_indent: u32,
    pub strategy: Strategy,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct Row {
    pub text: Range<usize>,
    pub next: usize,
    pub indent: u32,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum WrapError {
    InvalidWidth,
    InvalidBreaks,
}

/// Candidate costs are percentages of one viewport width squared. Scan only
/// the supplied authored source. Quoted text and comments stay intact.
/// Extended quote delimiters protect literal punctuation before testing separators.
pub fn code_breaks(source: &str) -> Vec<(Break, u32)> {
    let bytes = source.as_bytes();
    let mut points = Vec::new();
    let mut i = 0;
    let mut previous = None;
    let mut depth = 0usize;
    let separator_cost = |depth: usize| depth.saturating_sub(1).min(4) as u32 * 24;
    while i < bytes.len() {
        let current = bytes[i];
        if current == b'\n' {
            previous = None;
            i += 1;
            continue;
        }
        if current == b'/' && bytes.get(i + 1) == Some(&b'/') {
            i += bytes[i..]
                .iter()
                .position(|&byte| byte == b'\n')
                .unwrap_or(bytes.len() - i);
            continue;
        }
        if current == b'/' && bytes.get(i + 1) == Some(&b'*') {
            let Some(end) = block_comment_end(bytes, i) else {
                break;
            };
            i = end;
            previous = Some(b'/');
            continue;
        }
        if matches!(current, b'\'' | b'"' | b'\x60') {
            if current == b'"'
                && let Some(end) = rust_hash_quote_end(source, i)
                    .or_else(|| {
                        interpolation_delimiter(bytes, i)
                            .map(|delimiter| interpolated_quote_end(bytes, i, delimiter))
                    })
                    .or_else(|| extended_double_quote_end(bytes, i))
            {
                i = end;
                previous = Some(current);
                continue;
            }
            i = simple_quote_end(bytes, i);
            previous = Some(current);
            continue;
        }
        let end = i;
        if matches!(current, b' ' | b'\t') {
            while matches!(bytes.get(i), Some(b' ' | b'\t')) {
                i += 1;
            }
            if let Some(previous) = previous {
                let cost = match previous {
                    b',' | b';' => separator_cost(depth),
                    b'(' | b'[' | b'{' => 30,
                    b'+' | b'-' | b'*' | b'/' | b'=' | b'|' | b'&' => 22,
                    _ => 55,
                };
                if i < bytes.len() {
                    points.push((
                        Break {
                            end,
                            next: i,
                            mandatory: false,
                        },
                        cost,
                    ));
                }
            }
            continue;
        }
        if current == b'.'
            && end > 0
            && bytes[end - 1] != b'.'
            && previous.is_some_and(|byte| !byte.is_ascii_digit())
            && bytes
                .get(i + 1)
                .is_some_and(|byte| byte.is_ascii_alphabetic() || *byte == b'_')
        {
            if let Some((_, cost)) = points.last_mut().filter(|(last, _)| last.next == end) {
                *cost = (*cost).min(8);
            } else {
                points.push((
                    Break {
                        end,
                        next: end,
                        mandatory: false,
                    },
                    8,
                ));
            }
        }
        match current {
            b'(' | b'[' | b'{' => depth += 1,
            b')' | b']' | b'}' => depth = depth.saturating_sub(1),
            _ => {}
        }
        i += 1;
        if i < bytes.len() && matches!(current, b',' | b';') && !matches!(bytes[i], b' ' | b'\t') {
            points.push((
                Break {
                    end: i,
                    next: i,
                    mandatory: false,
                },
                separator_cost(depth),
            ));
        }
        previous = Some(current);
    }
    if !source.is_empty() {
        points.retain(|(point, _)| {
            grapheme_boundary(source, point.end)
                && (point.end == point.next || grapheme_boundary(source, point.next))
        });
        if bytes.contains(&b'\n') {
            return merge_code_line_endings(source, points);
        }
        let end = source.trim_end_matches([' ', '\t']).len();
        let previous = points.last().map_or(0, |(point, _)| point.next);
        points.push((code_line_ending(source, end.max(previous), source.len()), 0));
    }
    points
}

fn code_line_ending(source: &str, end: usize, next: usize) -> Break {
    Break {
        end: complete_visible_end(source, end, next),
        next,
        mandatory: true,
    }
}

fn merge_code_line_endings(source: &str, points: Vec<(Break, u32)>) -> Vec<(Break, u32)> {
    let mut merged = Vec::with_capacity(points.len());
    let mut pending = points.into_iter().peekable();
    let mut row_start = 0;
    for (newline, _) in source.match_indices('\n') {
        let row = source[row_start..newline]
            .strip_suffix('\r')
            .unwrap_or(&source[row_start..newline]);
        let end = row_start + row.trim_end_matches([' ', '\t']).len();
        let hard = code_line_ending(source, end, newline + 1);
        while pending
            .peek()
            .is_some_and(|(point, _)| point.next < hard.end)
        {
            merged.push(pending.next().unwrap());
        }
        while pending
            .peek()
            .is_some_and(|(point, _)| point.next <= hard.next)
        {
            pending.next();
        }
        merged.push((hard, 0));
        row_start = hard.next;
    }
    merged.extend(pending);
    if row_start < source.len() {
        let end = row_start + source[row_start..].trim_end_matches([' ', '\t']).len();
        let previous = merged.last().map_or(row_start, |(point, _)| point.next);
        merged.push((code_line_ending(source, end.max(previous), source.len()), 0));
    }
    merged
}

fn complete_visible_end(source: &str, mut end: usize, next: usize) -> usize {
    while end < next && !grapheme_boundary(source, end) {
        end += source[end..next].chars().next().unwrap().len_utf8();
    }
    end
}

fn grapheme_boundary(source: &str, byte: usize) -> bool {
    let bytes = source.as_bytes();
    if byte == 0 || byte == bytes.len() {
        return true;
    }
    if bytes[byte - 1].is_ascii() && bytes[byte].is_ascii() {
        return (bytes[byte - 1], bytes[byte]) != (b'\r', b'\n');
    }
    source.is_char_boundary(byte)
        && GraphemeCursor::new(byte, bytes.len(), true).is_boundary(source, 0) == Ok(true)
}

fn block_comment_end(bytes: &[u8], from: usize) -> Option<usize> {
    bytes[from + 2..]
        .windows(2)
        .position(|pair| pair == b"*/")
        .map(|relative| from + 4 + relative)
}

fn simple_quote_end(bytes: &[u8], quote: usize) -> usize {
    let mut at = quote + 1;
    while let Some(&byte) = bytes.get(at) {
        if matches!(byte, b'\r' | b'\n') && bytes[quote] != b'\x60' {
            break;
        }
        at += 1;
        if byte == bytes[quote] {
            break;
        }
        if byte == b'\\' {
            at = (at + 1).min(bytes.len());
        }
    }
    at
}

fn byte_run(bytes: &[u8], byte: u8) -> usize {
    bytes
        .iter()
        .take_while(|&&candidate| candidate == byte)
        .count()
}

#[derive(Clone, Copy)]
enum InterpolationDelimiter {
    Regular,
    Verbatim,
    Raw { quotes: usize, braces: usize },
}

impl InterpolationDelimiter {
    fn quote_count(self) -> usize {
        match self {
            Self::Raw { quotes, .. } => quotes,
            _ => 1,
        }
    }

    fn brace_count(self) -> usize {
        match self {
            Self::Raw { braces, .. } => braces,
            _ => 1,
        }
    }
}

fn interpolation_delimiter(bytes: &[u8], quote: usize) -> Option<InterpolationDelimiter> {
    let prefix = &bytes[..quote];
    if prefix.ends_with(b"$@") || prefix.ends_with(b"@$") {
        return Some(InterpolationDelimiter::Verbatim);
    }
    if !prefix.ends_with(b"$") {
        return None;
    }
    let braces = prefix
        .iter()
        .rev()
        .take_while(|&&byte| byte == b'$')
        .count();
    let quotes = byte_run(&bytes[quote..], b'"');
    if quotes >= 3 {
        Some(InterpolationDelimiter::Raw { quotes, braces })
    } else if braces == 1 {
        Some(InterpolationDelimiter::Regular)
    } else {
        None
    }
}

fn interpolated_quote_end(bytes: &[u8], quote: usize, delimiter: InterpolationDelimiter) -> usize {
    #[derive(Clone, Copy)]
    enum Phase {
        Text,
        Expression(usize),
        Format,
    }
    struct Literal {
        delimiter: InterpolationDelimiter,
        phase: Phase,
    }

    let mut literals = vec![Literal {
        delimiter,
        phase: Phase::Text,
    }];
    let mut at = quote + delimiter.quote_count();
    while let Some(&byte) = bytes.get(at) {
        let literal = literals.last_mut().unwrap();
        let next = bytes.get(at + 1).copied();
        if byte == b'}' && matches!(literal.phase, Phase::Expression(0) | Phase::Format) {
            let count = literal.delimiter.brace_count();
            let run = byte_run(&bytes[at..], b'}');
            if run >= count {
                literal.phase = Phase::Text;
                at += count;
            } else {
                at += run;
            }
            continue;
        }

        let mut advance = 1;
        match literal.phase {
            Phase::Text | Phase::Format => match (literal.delimiter, byte) {
                (InterpolationDelimiter::Regular, b'\\') if next.is_some() => advance = 2,
                (InterpolationDelimiter::Verbatim, b'"') if next == Some(b'"') => advance = 2,
                (delimiter, b'"') => {
                    if matches!(delimiter, InterpolationDelimiter::Raw { .. }) {
                        advance = byte_run(&bytes[at..], b'"');
                    }
                    if matches!(literal.phase, Phase::Text) && advance == delimiter.quote_count() {
                        literals.pop();
                        if literals.is_empty() {
                            return at + advance;
                        }
                    }
                }
                (InterpolationDelimiter::Raw { braces, .. }, b'{')
                    if matches!(literal.phase, Phase::Text) =>
                {
                    advance = byte_run(&bytes[at..], b'{');
                    if advance >= braces {
                        literal.phase = Phase::Expression(0);
                    }
                }
                (_, b'{') if matches!(literal.phase, Phase::Text) => {
                    if next == Some(b'{') {
                        advance = 2;
                    } else {
                        literal.phase = Phase::Expression(0);
                    }
                }
                _ => {}
            },
            Phase::Expression(depth) => match byte {
                b'/' if next == Some(b'/') => {
                    at += bytes[at..]
                        .iter()
                        .position(|&byte| byte == b'\n')
                        .unwrap_or(bytes.len() - at);
                    continue;
                }
                b'/' if next == Some(b'*') => {
                    at = block_comment_end(bytes, at).unwrap_or(bytes.len());
                    continue;
                }
                b'"' => {
                    if let Some(delimiter) = interpolation_delimiter(bytes, at) {
                        literals.push(Literal {
                            delimiter,
                            phase: Phase::Text,
                        });
                        advance = delimiter.quote_count();
                    } else {
                        at = extended_double_quote_end(bytes, at)
                            .unwrap_or_else(|| simple_quote_end(bytes, at));
                        continue;
                    }
                }
                b'\'' => {
                    at = simple_quote_end(bytes, at);
                    continue;
                }
                b'{' | b'(' | b'[' => literal.phase = Phase::Expression(depth + 1),
                b'}' | b')' | b']' => literal.phase = Phase::Expression(depth.saturating_sub(1)),
                b':' if next == Some(b':') => advance = 2,
                b':' if depth == 0 => literal.phase = Phase::Format,
                _ => {}
            },
        }
        at += advance;
    }
    bytes.len()
}

fn extended_double_quote_end(bytes: &[u8], quote: usize) -> Option<usize> {
    let prefix = &bytes[..quote];
    if prefix.ends_with(b"@") || prefix.ends_with(b"@$") {
        let mut start = quote + 1;
        while let Some(relative) = bytes[start..].iter().position(|&byte| byte == b'"') {
            let after = start + relative + 1;
            if bytes.get(after) != Some(&b'"') {
                return Some(after);
            }
            start = after + 1;
        }
        return Some(bytes.len());
    }

    let count = byte_run(&bytes[quote..], b'"');
    if count < 3 {
        return None;
    }
    let mut start = quote + count;
    while let Some(relative) = bytes[start..].iter().position(|&byte| byte == b'"') {
        let found = start + relative;
        let closing = byte_run(&bytes[found..], b'"');
        start = found + closing;
        if closing == count {
            return Some(start);
        }
    }
    // A run of six quotes also represents an empty triple-quoted string.
    // Prefer the complete raw delimiter when present, otherwise keep that
    // empty literal from absorbing its neighboring source.
    Some(if count == 6 {
        quote + count
    } else {
        bytes.len()
    })
}

fn rust_hash_quote_end(source: &str, quote: usize) -> Option<usize> {
    let bytes = source.as_bytes();
    let hashes = bytes[..quote]
        .iter()
        .rev()
        .take_while(|&&byte| byte == b'#')
        .count();
    if !(1..=255).contains(&hashes) {
        return None;
    }
    let hashes_start = quote - hashes;
    let r = hashes_start.checked_sub(1)?;
    if bytes[r] != b'r' {
        return None;
    }
    let prefix = r - usize::from(r > 0 && matches!(bytes[r - 1], b'b' | b'c'));
    if source[..prefix]
        .chars()
        .next_back()
        .is_some_and(|previous| previous.is_alphanumeric() || previous == '_')
    {
        return None;
    }
    let delimiter = &bytes[hashes_start..quote];
    for (relative, &byte) in bytes[quote + 1..].iter().enumerate() {
        let after = quote + 2 + relative;
        if byte == b'"' && bytes[after..].starts_with(delimiter) {
            return Some(after + hashes);
        }
    }
    // While the user is still typing the closer, keep the rest of this line intact.
    Some(bytes.len())
}
/// Display text for one prose block, with byte coordinates relative to that block.
#[derive(Debug)]
pub struct ProseParagraph {
    text: String,
    collapsed_endings: Vec<CollapsedEnding>,
}

#[derive(Debug)]
struct CollapsedEnding {
    source: usize,
    display: usize,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct InvalidSoftEnding;

impl ProseParagraph {
    /// Supply strictly increasing starts of the LF, CRLF or CR endings to fold.
    pub fn new(source: &str, soft_endings: &[usize]) -> Result<Self, InvalidSoftEnding> {
        let mut text = String::with_capacity(source.len());
        let mut collapsed_endings = Vec::new();
        let mut consumed = 0;
        for &offset in soft_endings {
            if offset < consumed {
                return Err(InvalidSoftEnding);
            }
            let ending = match source.as_bytes().get(offset) {
                Some(b'\r') if source.as_bytes().get(offset + 1) == Some(&b'\n') => 2,
                Some(b'\r') => 1,
                Some(b'\n') if offset == 0 || source.as_bytes()[offset - 1] != b'\r' => 1,
                _ => return Err(InvalidSoftEnding),
            };
            text.push_str(&source[consumed..offset]);
            if ending == 2 {
                collapsed_endings.push(CollapsedEnding {
                    source: offset,
                    display: text.len(),
                });
            }
            text.push(' ');
            consumed = offset + ending;
        }
        text.push_str(&source[consumed..]);
        Ok(Self {
            text,
            collapsed_endings,
        })
    }

    pub fn text(&self) -> &str {
        &self.text
    }

    pub fn source_offset(&self, display: usize) -> Option<usize> {
        self.text.is_char_boundary(display).then(|| {
            display
                + self
                    .collapsed_endings
                    .partition_point(|ending| ending.display < display)
        })
    }

    pub fn display_offset(&self, source: usize) -> Option<usize> {
        let preceding = self
            .collapsed_endings
            .partition_point(|ending| ending.source < source);
        if preceding > 0 && self.collapsed_endings[preceding - 1].source + 1 == source {
            return None;
        }
        let display = source - preceding;
        self.text.is_char_boundary(display).then_some(display)
    }
}
/// Choose visual rows over a paragraph or logical source line.
///
/// Candidates are sorted by their consumed end. Every candidate, including
/// the final one, must be present at most once. This function never reads a
/// document prefix outside the supplied slice.
pub fn wrap(
    source: &str,
    breaks: &[MeasuredBreak],
    options: Options,
) -> Result<Vec<Row>, WrapError> {
    wrap_rows(source, breaks, options, false, false)
}

fn wrap_rows(
    source: &str,
    breaks: &[MeasuredBreak],
    options: Options,
    code: bool,
    starts_at_continuation: bool,
) -> Result<Vec<Row>, WrapError> {
    if options.width == 0 || options.continuation_indent >= options.width {
        return Err(WrapError::InvalidWidth);
    }
    validate(source, breaks)?;
    if breaks.is_empty() {
        return Ok(vec![Row {
            text: 0..0,
            next: 0,
            indent: 0,
        }]);
    }

    let mut chosen = Vec::new();
    let mut start = 0;
    for (index, point) in breaks.iter().enumerate() {
        if !point.location.mandatory && index + 1 < breaks.len() {
            continue;
        }
        let unindented = if code {
            (start > 0 || !starts_at_continuation).then_some(start)
        } else {
            Some(0)
        };
        match options.strategy {
            Strategy::FirstFit => {
                first_fit(breaks, start, index + 1, options, unindented, &mut chosen)
            }
            Strategy::Balanced => {
                balanced(breaks, start, index + 1, options, unindented, &mut chosen)
            }
        }
        start = index + 1;
    }
    let mut start = 0;
    let mut indent = if starts_at_continuation {
        options.continuation_indent
    } else {
        0
    };
    Ok(chosen
        .into_iter()
        .map(|index| {
            let location = breaks[index].location;
            let result = Row {
                text: start..location.end,
                next: location.next,
                indent,
            };
            start = location.next;
            indent = if code && location.mandatory {
                0
            } else {
                options.continuation_indent
            };
            result
        })
        .collect())
}

fn validate(source: &str, breaks: &[MeasuredBreak]) -> Result<(), WrapError> {
    let mut consumed = 0;
    let mut advance = 0;
    for point in breaks {
        let Break { end, next, .. } = point.location;
        if end < consumed
            || next <= consumed
            || point.end_width < advance
            || point.next_width < point.end_width
            || !source
                .get(end..next)
                .is_some_and(|tail| tail.chars().all(char::is_whitespace))
        {
            return Err(WrapError::InvalidBreaks);
        }
        consumed = next;
        advance = point.next_width;
    }
    if consumed != source.len() {
        return Err(WrapError::InvalidBreaks);
    }
    Ok(())
}

// A state names the next candidate, so zero is the start of the source.
fn row_width(breaks: &[MeasuredBreak], from: usize, to: usize) -> u32 {
    let start = if from == 0 {
        0
    } else {
        breaks[from - 1].next_width
    };
    breaks[to - 1].end_width - start
}

fn available(options: Options, from: usize, unindented: Option<usize>) -> u32 {
    if Some(from) == unindented {
        options.width
    } else {
        options.width - options.continuation_indent
    }
}

fn first_fit(
    breaks: &[MeasuredBreak],
    mut start: usize,
    end: usize,
    options: Options,
    unindented: Option<usize>,
    chosen: &mut Vec<usize>,
) {
    while start < end {
        let width = available(options, start, unindented);
        let mut next = start + 1;
        while next < end && row_width(breaks, start, next + 1) <= width {
            next += 1;
        }
        chosen.push(next - 1);
        start = next;
    }
}

fn balanced(
    breaks: &[MeasuredBreak],
    start: usize,
    end: usize,
    options: Options,
    unindented: Option<usize>,
    chosen: &mut Vec<usize>,
) {
    if row_width(breaks, start, end) <= available(options, start, unindented) {
        chosen.push(end - 1);
        return;
    }

    struct Candidate {
        from: usize,
        first: usize,
        through: usize,
    }

    let mut candidates: std::collections::VecDeque<Candidate> = std::collections::VecDeque::new();
    let mut costs = Vec::with_capacity(end - start + 1);
    let mut predecessors = Vec::with_capacity(end - start + 1);
    let mut through = start;
    costs.push(0);
    predecessors.push(start);

    for to in start + 1..=end {
        while candidates
            .front()
            .is_some_and(|candidate| candidate.through < to)
            || candidates
                .get(1)
                .is_some_and(|candidate| candidate.first <= to)
        {
            candidates.pop_front();
        }

        let final_row = to == end;
        let mut best = (u128::MAX, to - 1);
        let mut consider = |from| {
            let width = row_width(breaks, from, to);
            let room = available(options, from, unindented);
            if width <= room || from + 1 == to {
                let cost = if final_row && width <= room {
                    costs[from - start]
                } else {
                    transition_cost(costs[from - start], room, width)
                };
                best = best.min((cost, from));
            }
        };
        if final_row {
            // A fitting final row is unpenalized. Its predecessor minimizes
            // the accumulated cost, independent of the final row's width.
            for from in start..to {
                consider(from);
            }
        } else {
            // The first row may have extra room. An overwide item has a
            // mandatory singleton fallback outside the feasible candidates.
            consider(start);
            if let Some(candidate) = candidates.front() {
                consider(candidate.from);
            }
            consider(to - 1);
        }
        let penalty = if final_row {
            0
        } else {
            u128::from(breaks[to - 1].penalty)
        };
        costs.push(best.0 + penalty);
        predecessors.push(best.1);
        if final_row {
            break;
        }

        let from = to;
        let room = available(options, from, unindented);
        through = through.max(from);
        while through + 1 < end && row_width(breaks, from, through + 1) <= room {
            through += 1;
        }
        if through == from {
            continue;
        }

        let first_future = from + 1;
        let mut first = first_future;
        while let Some(previous) = candidates.back() {
            let compare_from = previous.first.max(first_future);
            let mut lower = compare_from;
            let mut upper = (previous.through + 1).max(lower);
            // Once a later starting row wins, it stays better as the ending
            // advances, or the preceding row runs out of room.
            while lower < upper {
                let middle = lower + (upper - lower) / 2;
                let new =
                    transition_cost(costs[from - start], room, row_width(breaks, from, middle));
                let old = transition_cost(
                    costs[previous.from - start],
                    room,
                    row_width(breaks, previous.from, middle),
                );
                if new < old {
                    upper = middle;
                } else {
                    lower = middle + 1;
                }
            }
            first = lower;
            if first > compare_from {
                break;
            }
            candidates.pop_back();
        }
        if candidates.is_empty() {
            first = first_future;
        }
        if first <= through {
            candidates.push_back(Candidate {
                from,
                first,
                through,
            });
        }
    }

    let old_len = chosen.len();
    let mut to = end;
    while to > start {
        chosen.push(to - 1);
        to = predecessors[to - start];
    }
    chosen[old_len..].reverse();
}

fn transition_cost(previous: u128, room: u32, width: u32) -> u128 {
    let slack = u128::from(room.abs_diff(width));
    previous + slack * slack
}
/// Code break opportunities indexed by authored UTF-16 offset.
pub struct CodeWrapIndex {
    source: String,
    points: Vec<IndexedCodeBreak>,
    continuing: bool,
}

struct IndexedCodeBreak {
    end: usize,
    next: usize,
    location: Break,
    cost: u32,
}

impl CodeWrapIndex {
    pub fn new(source: String) -> Self {
        let breaks = code_breaks(&source);
        Self::index(source, breaks, false)
    }

    #[cfg(feature = "ffi")]
    pub(crate) fn from_snapshot(source: &crate::Snapshot, range: Range<usize>) -> Option<Self> {
        let start = source.utf16_to_byte(range.start)?;
        let end = source.utf16_to_byte(range.end)?;
        let mut text = String::with_capacity(end.checked_sub(start)?);
        text.extend(source.chunks(start..end)?);
        Some(Self::new(text))
    }

    fn index(source: String, breaks: Vec<(Break, u32)>, continuing: bool) -> Self {
        if source.is_ascii() {
            let points = breaks
                .into_iter()
                .map(|(location, cost)| IndexedCodeBreak {
                    end: location.end,
                    next: location.next,
                    location,
                    cost,
                })
                .collect();
            return Self {
                source,
                points,
                continuing,
            };
        }
        let mut points = Vec::with_capacity(breaks.len());
        let units = |part: &str| {
            if part.is_ascii() {
                part.len()
            } else {
                part.encode_utf16().count()
            }
        };
        let mut previous_byte = 0;
        let mut previous_units = 0;
        for (location, cost) in breaks {
            let end = previous_units + units(&source[previous_byte..location.end]);
            let next = end + units(&source[location.end..location.next]);
            points.push(IndexedCodeBreak {
                end,
                next,
                location,
                cost,
            });
            previous_byte = location.next;
            previous_units = next;
        }
        Self {
            source,
            points,
            continuing,
        }
    }

    #[cfg(all(target_arch = "wasm32", feature = "ffi"))]
    pub(crate) fn from_window(
        source: String,
        breaks: Vec<(Break, u32)>,
        continuing: bool,
    ) -> Option<Self> {
        let (last, _) = breaks.last()?;
        if !last.mandatory || last.next != source.len() {
            return None;
        }
        let mut previous = 0;
        for (point, _) in &breaks {
            if point.end < previous
                || point.next <= previous
                || point.end > point.next
                || point.next > source.len()
                || !grapheme_boundary(&source, point.end)
                || !grapheme_boundary(&source, point.next)
            {
                return None;
            }
            previous = point.next;
        }
        Some(Self::index(source, breaks, continuing))
    }

    pub(crate) fn continues_at(&self, start: usize) -> Option<bool> {
        if start == 0 {
            return Some(self.continuing);
        }
        let previous = self
            .points
            .binary_search_by_key(&start, |entry| entry.next)
            .ok()?;
        Some(!self.points[previous].location.mandatory)
    }

    /// Return the last legal window end at or before this UTF-16 offset.
    pub fn window_end(&self, maximum: usize) -> Option<usize> {
        let index = self.points.partition_point(|point| point.next <= maximum);
        Some(self.points.get(index.checked_sub(1)?)?.next)
    }

    /// Visit protected UTF-16 intervals clipped to the mounted range.
    /// Return false for an invalid window or when the visitor stops early.
    pub fn visit_runs(
        &self,
        range: Range<usize>,
        mut visit: impl FnMut(Range<usize>) -> bool,
    ) -> bool {
        if range.is_empty()
            || self
                .points
                .last()
                .is_none_or(|point| point.next < range.end)
        {
            return false;
        }
        let first = self
            .points
            .partition_point(|point| point.next <= range.start);
        let mut previous = range.start;
        for point in &self.points[first..] {
            let end = point.end.min(range.end);
            if end.saturating_sub(previous) > 1 && !visit(previous..end) {
                return false;
            }
            if point.next >= range.end {
                break;
            }
            previous = point.next;
        }
        true
    }

    /// Lay out a UTF-16 window. Measures and returned rows use window-local UTF-8 bytes.
    pub fn wrap_window(
        &self,
        range: Range<usize>,
        options: Options,
        mut measure: impl FnMut(usize) -> Option<u32>,
    ) -> Option<Vec<Row>> {
        if options.width == 0 || options.continuation_indent >= options.width {
            return None;
        }
        let continuing = self.continues_at(range.start)?;
        let (slice, points) = self.window(range)?;
        let measured = measure_breaks(points, options.width, &mut measure)?;
        wrap_rows(slice, &measured, options, true, continuing).ok()
    }

    pub(crate) fn window(
        &self,
        range: Range<usize>,
    ) -> Option<(&str, impl Iterator<Item = (Break, u32)> + '_)> {
        if range.is_empty() {
            return None;
        }
        let (first, start) = if range.start == 0 {
            (0, 0)
        } else {
            let first = self
                .points
                .binary_search_by_key(&range.start, |entry| entry.next)
                .ok()?;
            (first + 1, self.points[first].location.next)
        };
        let last = self
            .points
            .binary_search_by_key(&range.end, |entry| entry.next)
            .ok()?;
        let end = self.points[last].location.next;
        let slice = self.source.get(start..end)?;
        let points = self.points.get(first..=last)?.iter().map(move |entry| {
            let point = entry.location;
            (
                Break {
                    end: point.end - start,
                    next: point.next - start,
                    mandatory: point.mandatory || point.next == end,
                },
                entry.cost,
            )
        });
        Some((slice, points))
    }
}

#[cfg(feature = "ffi")]
pub(crate) fn measure_and_wrap(
    source: &str,
    points: impl IntoIterator<Item = (Break, u32)>,
    options: Options,
    mut measure: impl FnMut(usize) -> Option<u32>,
) -> Option<Vec<Row>> {
    let breaks = measure_breaks(points, options.width, &mut measure)?;
    wrap(source, &breaks, options).ok()
}

fn measure_breaks(
    points: impl IntoIterator<Item = (Break, u32)>,
    width: u32,
    measure: &mut impl FnMut(usize) -> Option<u32>,
) -> Option<Vec<MeasuredBreak>> {
    let mut breaks = Vec::new();
    let width = u128::from(width);
    for (location, weight) in points {
        let end_width = measure(location.end)?;
        let next_width = if location.end == location.next {
            end_width
        } else {
            measure(location.next)?
        };
        let penalty = (width * width * u128::from(weight) / 100).min(u128::from(u32::MAX)) as u32;
        breaks.push(MeasuredBreak {
            location,
            end_width,
            next_width,
            penalty,
        });
    }
    Some(breaks)
}

/// Measure ordinary prose breaks first, then split only rows that overflow.
/// If the host declines an interior grapheme advance, retain that row intact.
pub fn measure_prose_and_wrap(
    source: &str,
    options: Options,
    mut measure: impl FnMut(usize) -> Option<u32>,
) -> Option<Vec<Row>> {
    let breaks = measure_breaks(
        prose_breaks(source).map(|point| (point, 0)),
        options.width,
        &mut measure,
    )?;
    let rows = wrap(source, &breaks, options).ok()?;
    if breaks.is_empty() {
        return Some(rows);
    }

    let mut result = Vec::with_capacity(rows.len());
    let mut remaining = breaks.iter();
    let mut start_width = 0;
    for row in rows {
        let boundary = remaining.find(|point| point.location.next == row.next)?;
        if boundary.end_width - start_width > options.width - row.indent
            && let Some(pieces) = split_prose_overflow(
                source,
                &row,
                start_width,
                boundary.end_width,
                options,
                &mut measure,
            )
        {
            result.extend(pieces);
        } else {
            result.push(row);
        }
        start_width = boundary.next_width;
    }
    Some(result)
}

fn split_prose_overflow(
    source: &str,
    row: &Row,
    initial_width: u32,
    final_width: u32,
    options: Options,
    measure: &mut impl FnMut(usize) -> Option<u32>,
) -> Option<Vec<Row>> {
    let mut start = row.text.start;
    let mut indent = row.indent;
    let mut width_at_start = initial_width;
    let mut previous = (start, initial_width);
    let mut pieces = Vec::new();
    let edges = source[row.text.clone()]
        .grapheme_indices(true)
        .skip(1)
        .map(|(offset, _)| row.text.start + offset)
        .chain(std::iter::once(row.text.end));
    for edge in edges {
        let advance = if edge == row.text.end {
            final_width
        } else {
            measure(edge)?
        };
        if advance < previous.1 || advance > final_width {
            return None;
        }
        if advance - width_at_start > options.width - indent && previous.0 > start {
            pieces.push(Row {
                text: start..previous.0,
                next: previous.0,
                indent,
            });
            (start, width_at_start) = previous;
            indent = options.continuation_indent;
        }
        previous = (edge, advance);
    }
    pieces.push(Row {
        text: start..row.text.end,
        next: row.next,
        indent,
    });
    Some(pieces)
}

#[cfg(feature = "ffi")]
mod ffi {
    use super::{
        Break, CodeWrapIndex, MeasuredBreak, Options, ProseParagraph, Row, Strategy, code_breaks,
        measure_and_wrap, measure_prose_and_wrap, wrap,
    };
    use std::{ffi::c_void, mem::size_of, ptr, slice, str};

    #[repr(C)]
    struct WrapBreak {
        end: usize,
        next: usize,
        end_width: u32,
        next_width: u32,
        penalty: u32,
        mandatory: bool,
    }

    #[repr(C)]
    struct WrapRow {
        start: usize,
        end: usize,
        next: usize,
        indent: u32,
    }

    type Measure = unsafe extern "C" fn(*mut c_void, usize, *mut u32) -> bool;

    // SAFETY: the caller supplies an aligned, readable array of the given length.
    unsafe fn input<'a, T>(data: *const T, len: usize) -> Option<&'a [T]> {
        if len == 0 {
            return Some(&[]);
        }
        if data.is_null() || len > isize::MAX as usize / size_of::<T>() {
            return None;
        }
        Some(unsafe { slice::from_raw_parts(data, len) })
    }

    fn options(width: u32, continuation_indent: u32, balanced: bool) -> Options {
        Options {
            width,
            continuation_indent,
            strategy: if balanced {
                Strategy::Balanced
            } else {
                Strategy::FirstFit
            },
        }
    }

    fn owned(result: Option<Vec<Row>>) -> *mut Vec<Row> {
        result.map_or(ptr::null_mut(), |rows| Box::into_raw(Box::new(rows)))
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_code_wrap_index_open(
        data: *const u8,
        len: usize,
    ) -> *mut CodeWrapIndex {
        unsafe { input(data, len) }
            .and_then(|bytes| str::from_utf8(bytes).ok())
            .map_or(ptr::null_mut(), |text| {
                Box::into_raw(Box::new(CodeWrapIndex::new(text.into())))
            })
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_code_wrap_index_snapshot(
        source: *const crate::Snapshot,
        start: usize,
        end: usize,
    ) -> *mut CodeWrapIndex {
        // SAFETY: the caller retains this immutable snapshot throughout the call.
        unsafe { source.as_ref() }
            .and_then(|source| CodeWrapIndex::from_snapshot(source, start..end))
            .map_or(ptr::null_mut(), |index| Box::into_raw(Box::new(index)))
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_code_wrap_index_close(index: *mut CodeWrapIndex) {
        if !index.is_null() {
            drop(unsafe { Box::from_raw(index) });
        }
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_code_wrap_window_end(
        index: *const CodeWrapIndex,
        maximum: usize,
    ) -> usize {
        unsafe { index.as_ref() }
            .and_then(|index| index.window_end(maximum))
            .unwrap_or(0)
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_code_wrap_visit_runs(
        index: *const CodeWrapIndex,
        start: usize,
        end: usize,
        context: *mut c_void,
        visit: Option<unsafe extern "C" fn(*mut c_void, usize, usize) -> bool>,
    ) -> bool {
        let (Some(index), Some(visit)) = (unsafe { index.as_ref() }, visit) else {
            return false;
        };
        index.visit_runs(start..end, |run| unsafe {
            visit(context, run.start, run.end)
        })
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_code_wrap_window(
        index: *const CodeWrapIndex,
        start: usize,
        end: usize,
        width: u32,
        indent: u32,
        context: *mut c_void,
        measure: Option<Measure>,
    ) -> *mut Vec<Row> {
        owned((|| {
            let index = unsafe { index.as_ref() }?;
            index.wrap_window(
                start..end,
                options(width, indent, true),
                measured_prefix(context, measure?),
            )
        })())
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_paragraph_open(
        data: *const u8,
        len: usize,
        soft_endings: *const usize,
        count: usize,
    ) -> *mut ProseParagraph {
        let paragraph = (|| {
            let source = str::from_utf8(unsafe { input(data, len) }?).ok()?;
            ProseParagraph::new(source, unsafe { input(soft_endings, count) }?).ok()
        })();
        paragraph.map_or(ptr::null_mut(), |value| Box::into_raw(Box::new(value)))
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_paragraph_text(
        paragraph: *const ProseParagraph,
        len: *mut usize,
    ) -> *const u8 {
        let (Some(paragraph), Some(len)) = (unsafe { paragraph.as_ref() }, unsafe { len.as_mut() })
        else {
            return ptr::null();
        };
        let text = paragraph.text();
        *len = text.len();
        text.as_ptr()
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_paragraph_source_offset(
        paragraph: *const ProseParagraph,
        display: usize,
        source: *mut usize,
    ) -> bool {
        let offset = unsafe { paragraph.as_ref() }.and_then(|p| p.source_offset(display));
        if let (Some(offset), Some(source)) = (offset, unsafe { source.as_mut() }) {
            *source = offset;
            return true;
        }
        false
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_paragraph_display_offset(
        paragraph: *const ProseParagraph,
        source: usize,
        display: *mut usize,
    ) -> bool {
        let offset = unsafe { paragraph.as_ref() }.and_then(|p| p.display_offset(source));
        if let (Some(offset), Some(display)) = (offset, unsafe { display.as_mut() }) {
            *display = offset;
            return true;
        }
        false
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_paragraph_close(paragraph: *mut ProseParagraph) {
        if !paragraph.is_null() {
            drop(unsafe { Box::from_raw(paragraph) });
        }
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_wrap_measured(
        data: *const u8,
        len: usize,
        candidates: *const WrapBreak,
        count: usize,
        width: u32,
        indent: u32,
        balanced: bool,
    ) -> *mut Vec<Row> {
        owned((|| {
            let source = str::from_utf8(unsafe { input(data, len) }?).ok()?;
            let breaks: Vec<_> = unsafe { input(candidates, count) }?
                .iter()
                .map(|item| MeasuredBreak {
                    location: Break {
                        end: item.end,
                        next: item.next,
                        mandatory: item.mandatory,
                    },
                    end_width: item.end_width,
                    next_width: item.next_width,
                    penalty: item.penalty,
                })
                .collect();
            wrap(source, &breaks, options(width, indent, balanced)).ok()
        })())
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_wrap_prose(
        data: *const u8,
        len: usize,
        width: u32,
        balanced: bool,
        context: *mut c_void,
        measure: Option<Measure>,
    ) -> *mut Vec<Row> {
        owned((|| {
            let source = str::from_utf8(unsafe { input(data, len) }?).ok()?;
            let measure = measured_prefix(context, measure?);
            measure_prose_and_wrap(source, options(width, 0, balanced), measure)
        })())
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_wrap_code(
        data: *const u8,
        len: usize,
        width: u32,
        indent: u32,
        context: *mut c_void,
        measure: Option<Measure>,
    ) -> *mut Vec<Row> {
        owned((|| {
            let source = str::from_utf8(unsafe { input(data, len) }?).ok()?;
            let measure = measured_prefix(context, measure?);
            measure_and_wrap(
                source,
                code_breaks(source),
                options(width, indent, true),
                measure,
            )
        })())
    }

    fn measured_prefix(context: *mut c_void, measure: Measure) -> impl FnMut(usize) -> Option<u32> {
        move |byte| {
            let mut width = 0;
            unsafe { measure(context, byte, &mut width) }.then_some(width)
        }
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_wrap_count(result: *const Vec<Row>) -> usize {
        unsafe { result.as_ref() }.map_or(0, Vec::len)
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_wrap_row(
        result: *const Vec<Row>,
        index: usize,
        output: *mut WrapRow,
    ) -> bool {
        let (Some(row), Some(output)) = (
            unsafe { result.as_ref() }.and_then(|result| result.get(index)),
            unsafe { output.as_mut() },
        ) else {
            return false;
        };
        *output = WrapRow {
            start: row.text.start,
            end: row.text.end,
            next: row.next,
            indent: row.indent,
        };
        true
    }

    #[unsafe(no_mangle)]
    unsafe extern "C" fn hick_editor_wrap_close(result: *mut Vec<Row>) {
        if !result.is_null() {
            drop(unsafe { Box::from_raw(result) });
        }
    }
}
