<wrap:doc xmlns:wrap="http://www.hickorydocs.com/1.0">
# Choose soft breaks for prose and code

For editor hosts that can measure native glyph advances. Keep line breaks as
source ranges so a host can lay out, select and copy the underlying text without
writing newlines to the document. A prose host can use Unicode break
opportunities. A code host can supply boundaries from syntax, assign costs to
those boundaries and reserve visual indentation on continuation rows.

## Measure the legal opportunities

Widths are cumulative in a host-chosen fixed unit, such as sixty-fourths of a
point. Each candidate records the width up to the displayed end and up to the
start of the next row. Keeping both values allows spaces or a hard line ending
to remain in source while contributing neither trailing nor leading width at a
chosen break. A widget such as an inline equation can be measured as one advance.
Only complete whitespace graphemes may be trimmed. If a space shares a
grapheme with an adjoining source character, keep its advance in the visual
row. An authored line ending still belongs to the gap between rows.
Prose opportunities arrive in source order. Walk graphemes in the same order
when an opportunity touches Unicode, so a long run of regional indicators
does not need to recheck its prefix at every break.

Code needs different opportunities even when it uses the same font. Prefer
breaks after separators or before a member-access dot. Add a larger cost to
generic whitespace. Keep quoted strings and the rest of a line beginning at a
C-style comment marker intact. For a hash-delimited Rust literal, look for
the full closing delimiter so embedded quotes and punctuation do not create
breakpoints. Recognize the doubled quotes in C# verbatim strings and the
matching double-quote runs in raw strings. Neither form treats backslashes
as escapes. For regular, verbatim and raw C# interpolations, keep expression
delimiters, comments and nested strings inside their outer literal. A raw
literal's dollar count determines how many braces enclose an expression.
Keep shorter brace runs as text and count expression braces independently
of the literal's quote delimiter. A stack tracks nested interpolations
without recursing on source text. Protect an
unfinished literal through the end of the supplied source. When an index spans
several authored lines, keep each LF or CRLF as a hard break, including inside
a protected token. Resume a line comment at the next physical line. Both direct
wrapping and the code index use these
opportunities. All candidates keep graphemes intact at both edges of a break.
ASCII pairs give a direct answer except at CRLF. Where one edge touches
Unicode, check just that boundary with the entire line as context. A host
with a fuller lexer can use the measured candidate interface to supply
language-specific rules.

<wrap:copy id="editor-wrap-candidates">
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
</wrap:copy>

Within a nested call, the inner and outer commas are both legal visual
breaks. Charge more for the inner ones so an enclosing argument can stay
together when its width permits. This line-local scan also skips a closed
C-style block comment as a unit and resumes at the next token.

## Lay out prose across authored lines

A Markdown paragraph can span several source lines. The host already knows
which endings are soft from its document model. Pass those byte positions to
the paragraph projection. A soft ending becomes one display space before
shaping and Unicode break detection. All other characters, including explicit
line breaks and paragraph boundaries, retain their original break behavior.
This keeps Markdown rules about continuations, hard breaks and code fences in
the document model that identifies them.

Only CRLF changes the number of bytes. Keep a sparse offset table for those
endings so a row crossing one can still select and copy the original bytes.
The position between CR and LF has no separate caret in the display. Build
the projection from the paragraph slice the host is laying out, then measure
and wrap its display text using the same interface as a single line.

<wrap:copy id="editor-wrap-paragraph">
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
</wrap:copy>

## Select breaks without scanning the document prefix

The input is one layout unit, typically a paragraph or an authored line of code.
Validate it before starting. Each hard break ends an independent search. The
balanced search uses squared unused width on intermediate rows and explicitly
prices optional breaks. It leaves a fitting final row ragged. If a single
indivisible item exceeds the width, put it on its own row and leave its full
source addressable.

Each preceding break defines a candidate start. With a fixed continuation
width, a later start stays feasible at least as long as an earlier start.
As the row end advances, it can overtake the earlier start at most once.
Keep candidates in order of when they become cheapest. Binary search for
that changeover and remove candidates that can no longer win. The feasible
end advances monotonically too. This gives an exact search in logarithmic
amortized work per break, including paragraphs with a break at every glyph.
Compare the potentially wider first row separately. The free final row
chooses the least accumulated cost among all fitting starts in one pass.
Accumulate costs in 128 bits.

<wrap:copy id="editor-wrap-search">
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
</wrap:copy>

## Verify source identity and the two policies

With equal-width glyphs, first-fit packs three short words on the first row
and leaves the next row sparse. Balanced wrapping moves a word so both rows
are better filled. For code, a separator with a lower cost wins over a
fuller row that breaks inside an expression. The source ranges still refer
to the original input, covering even the spaces and CRLF consumed at a break.
Ideographic text can have a legal break after each glyph. The dense candidate
fixture checks that a wide viewport can still use its full row width, including
when an earlier hard break has already used the unindented first row.

<wrap:copy id="editor-wrap-witness">
use hick_editor::wrapping::{
    Break, CodeWrapIndex, MeasuredBreak, Options, ProseParagraph, Strategy, WrapError, code_breaks,
    measure_prose_and_wrap, prose_breaks, wrap,
};

#[test]
fn ascii_code_index_preserves_candidate_offsets_and_source() {
    let source = "call(alpha, \"quoted, .method\", beta).next()\r\n  tail // ignored, .dot";
    let index = CodeWrapIndex::new(source.to_owned());
    let candidates = code_breaks(source);
    for offset in 0..=source.len() {
        let expected = candidates
            .iter()
            .rev()
            .find(|(point, _)| point.next <= offset);
        assert_eq!(
            index.window_end(offset),
            expected.map(|(point, _)| point.next)
        );
    }
    let rows = index
        .wrap_window(0..source.len(), policy(Strategy::Balanced, 24), |byte| {
            Some(byte as u32)
        })
        .unwrap();
    assert_eq!(rows.last().unwrap().next, source.len());
    let crlf = source.find("\r\n").unwrap() + 1;
    assert!(
        rows.iter()
            .all(|row| row.text.end != crlf && row.next != crlf)
    );
}

#[test]
fn multiline_code_index_keeps_hard_breaks_and_protected_continuations() {
    let source = concat!(
        "call(before, /* comment, .hidden\r\n",
        "nested, .hidden */ after, done);\r\n",
        "var raw = \"\"\"\r\n",
        "A 🐝, .hidden = \"quote\"\r\n",
        "\"\"\"; call(after, again); // skipped, .hidden\r\n",
        "call(last, wrapped);\r\n",
    );
    let options = Options {
        width: 20,
        continuation_indent: 3,
        strategy: Strategy::Balanced,
    };
    let index = CodeWrapIndex::new(source.into());
    let candidates = code_breaks(source);
    let inside = [
        "nested, .hidden",
        "A 🐝, .hidden = \"quote\"",
        "skipped, .hidden",
    ];
    for text in inside {
        let start = source.find(text).unwrap();
        assert!(candidates.iter().all(|(point, _)| point.mandatory
            || point.next <= start
            || point.end >= start + text.len()));
    }
    let hard_ends: Vec<_> = source.match_indices('\n').map(|(at, _)| at + 1).collect();
    assert_eq!(
        candidates
            .iter()
            .filter(|(point, _)| point.mandatory)
            .map(|(point, _)| point.next)
            .collect::<Vec<_>>(),
        hard_ends
    );
    let total = source.encode_utf16().count();
    let rows = index
        .wrap_window(0..total, options, |byte| Some(byte as u32))
        .unwrap();
    for &end in &hard_ends {
        let row = rows.iter().position(|row| row.next == end).unwrap();
        assert_eq!(&source[rows[row].text.end..end], "\r\n");
        assert_eq!(
            index.window_end(source[..end].encode_utf16().count()),
            Some(source[..end].encode_utf16().count())
        );
        if let Some(following) = rows.get(row + 1) {
            assert_eq!(following.text.start, end);
            assert_eq!(following.indent, 0);
        }
    }
    let start = source[..hard_ends[0]].encode_utf16().count();
    let end = source[..hard_ends[1]].encode_utf16().count();
    let resumed = index
        .wrap_window(start..end, options, |byte| Some(byte as u32))
        .unwrap();
    assert_eq!(resumed[0].indent, 0);
    assert_eq!(resumed.last().unwrap().next, hard_ends[1] - hard_ends[0]);
    assert!(
        rows.iter()
            .any(|row| row.indent == options.continuation_indent)
    );
}

#[test]
fn mixed_code_index_agrees_with_full_grapheme_segmentation() {
    use unicode_segmentation::UnicodeSegmentation;

    for source in [
        "send(a,\u{301}b, emoji👩‍💻, 🇳🇿, e\u{301}, café)\r\n",
        "call(before, \u{301}after, \u{600}.method(), 🐝)",
        r##"render(first, r#"see 🐝, é, \"# still", last)"##,
    ] {
        let mut boundaries: Vec<_> = source.grapheme_indices(true).map(|(at, _)| at).collect();
        boundaries.push(source.len());
        let expected: Vec<_> = code_breaks(source)
            .into_iter()
            .filter(|(point, _)| {
                boundaries.binary_search(&point.end).is_ok()
                    && boundaries.binary_search(&point.next).is_ok()
            })
            .map(|(point, _)| source[..point.next].encode_utf16().count())
            .collect();
        let index = CodeWrapIndex::new(source.to_owned());
        for offset in 0..=source.encode_utf16().count() {
            assert_eq!(
                index.window_end(offset),
                expected.iter().copied().rfind(|&at| at <= offset),
                "{source:?} at {offset}",
            );
        }
    }
}

#[test]
fn protected_code_runs_are_clipped_at_native_window_edges() {
    let source = "α,  \"🐝 one, two\",  tail\r\n";
    let units = |text: &str| source[..source.find(text).unwrap()].encode_utf16().count();
    let index = CodeWrapIndex::new(source.to_owned());
    let quote = units("\"🐝");
    let clip = units(" one")..units("two") + 2;
    let tail = units("tail");
    let length = source.encode_utf16().count();
    let visit = |range| {
        let mut runs = Vec::new();
        assert!(index.visit_runs(range, |run| {
            runs.push(run);
            true
        }));
        runs
    };
    assert_eq!(
        visit(0..length),
        vec![0..2, quote..tail - 2, tail..length - 2]
    );
    assert_eq!(visit(clip.clone()), vec![clip]);
    assert_eq!(visit(tail - 1..length - 3), vec![tail..length - 3]);
    assert!(!index.visit_runs(0..length, |_| false));
    assert!(!index.visit_runs(0..length + 1, |_| unreachable!()));
}

#[test]
fn code_windows_keep_quotes_and_comments_intact_and_reuse_continuation_indent() {
    let quote = "quoted, .method \\\" (x) ".repeat(60);
    let comment = "ignored, .other (x) ".repeat(60);
    let source = format!("  outer(first, \"{quote}\", /* {comment}*/ second(α,β), tail);");
    let utf16 = |byte| source[..byte].encode_utf16().count();
    let index = CodeWrapIndex::new(source.clone());
    for protected in [&quote, &comment] {
        let at = source.find(protected).unwrap();
        assert!(index.window_end(utf16(at + protected.len() / 2)).unwrap() < utf16(at));
    }

    let start = source.find("second").unwrap();
    let end = source.encode_utf16().count();
    let window = &source[start..];
    let options = Options {
        width: 12,
        continuation_indent: 3,
        strategy: Strategy::Balanced,
    };
    let rows = index
        .wrap_window(utf16(start)..end, options, |byte| {
            Some(window[..byte].chars().count() as u32)
        })
        .unwrap();
    assert!(rows.len() > 1);
    assert!(rows.iter().all(|row| row.indent == 3));
    assert_eq!(rows[0].text.start, 0);
    assert_eq!(rows.last().unwrap().next, window.len());
    assert!(
        index
            .wrap_window((utf16(start) + 1)..end, options, |_| Some(0))
            .is_none()
    );
}

#[test]
fn overflowing_word_wraps_at_graphemes_and_consumes_the_original_crlf() {
    let word = "e\u{301}".repeat(6);
    let piece = "e\u{301}e\u{301}";
    let source = format!("ok {word}\r\nfin");
    let measure = |byte| Some(source[..byte].chars().count() as u32);
    for strategy in [Strategy::FirstFit, Strategy::Balanced] {
        let rows = measure_prose_and_wrap(&source, policy(strategy, 5), measure).unwrap();
        let displayed: Vec<_> = rows.iter().map(|row| &source[row.text.clone()]).collect();
        assert_eq!(displayed, ["ok", piece, piece, piece, "fin"]);
        assert_eq!(&source[rows[3].text.end..rows[3].next], "\r\n");
        assert!(
            rows.windows(2)
                .all(|pair| pair[0].next == pair[1].text.start)
        );
    }
}

#[test]
fn overflow_keeps_an_indivisible_emoji_and_a_sparse_host_keeps_its_original_row() {
    let source = "👩‍💻";
    let measured = measure_prose_and_wrap(source, policy(Strategy::Balanced, 1), |byte| {
        (byte == source.len()).then_some(3)
    })
    .unwrap();
    assert_eq!(measured.len(), 1);
    assert_eq!(measured[0].text, 0..source.len());

    let source = "ordinary";
    let measured = measure_prose_and_wrap(source, policy(Strategy::Balanced, 2), |byte| {
        (byte == source.len()).then_some(source.len() as u32)
    })
    .unwrap();
    assert_eq!(measured.len(), 1);
    assert_eq!(measured[0].text, 0..source.len());
}

#[test]
fn recognizes_code_breaks_without_splitting_strings_or_comments() {
    let source = "  call(alpha, \"not, a break\", beta).map(next) // comment, still comment";
    let breaks = code_breaks(source);
    let quote = source.find('"').unwrap()..source.rfind('"').unwrap() + 1;
    let comment = source.find("//").unwrap();
    assert!(
        breaks
            .iter()
            .any(|(point, cost)| *cost == 0 && source[..point.end].ends_with("alpha,"))
    );
    assert!(
        breaks
            .iter()
            .any(|(point, cost)| *cost == 8 && source[point.next..].starts_with(".map"))
    );
    assert!(breaks.iter().all(
        |(point, _)| point.mandatory || (!quote.contains(&point.end) && point.next <= comment)
    ));
}

#[test]
fn direct_and_indexed_code_wrap_share_grapheme_boundaries() {
    use unicode_segmentation::UnicodeSegmentation;

    let source = "call(first,\u{301}next, second \u{301}value, last) \u{600}   ";
    let interior = [
        source.find(",\u{301}").unwrap() + 1,
        source.find(" \u{301}").unwrap() + 1,
        source.len() - 3,
    ];
    let mut graphemes: Vec<_> = source
        .grapheme_indices(true)
        .map(|(byte, _)| byte)
        .collect();
    graphemes.push(source.len());
    for byte in interior {
        assert!(
            !graphemes.contains(&byte),
            "fixture offset {byte} is a grapheme boundary"
        );
    }
    let breaks = code_breaks(source);
    assert!(
        breaks
            .iter()
            .all(|(point, _)| graphemes.contains(&point.end) && graphemes.contains(&point.next))
    );
    assert_eq!(breaks.last().unwrap().0.next, source.len());
    assert_eq!(breaks.last().unwrap().0.end, source.len() - 2);
    assert!(
        breaks
            .iter()
            .any(|(point, _)| !point.mandatory && source[..point.end].ends_with("next,"))
    );

    let index = CodeWrapIndex::new(source.to_owned());
    let units = source.encode_utf16().count();
    assert_eq!(index.window_end(units), Some(units));
    let options = policy(Strategy::Balanced, 16);
    let advance = |offset| {
        graphemes
            .binary_search(&offset)
            .ok()
            .map(|width| width as u32)
    };
    let measured: Vec<_> = breaks
        .into_iter()
        .map(|(location, _)| MeasuredBreak {
            location,
            end_width: advance(location.end).unwrap(),
            next_width: advance(location.next).unwrap(),
            penalty: 0,
        })
        .collect();
    let direct = wrap(source, &measured, options).unwrap();
    let indexed = index.wrap_window(0..units, options, advance).unwrap();
    assert!(direct.len() > 1 && indexed.len() > 1);
    for row in direct.iter().chain(&indexed) {
        assert!(graphemes.contains(&row.text.start) && graphemes.contains(&row.text.end));
    }
}

#[test]
fn preserves_rust_hash_delimited_literals_in_direct_and_indexed_wrapping() {
    for literal in [
        r###"r##"quote "#, fake(a,b).chain and 🐝"##"###,
        r##"br#"byte "quote", fake(a,b)"#"##,
        r##"cr#"C "quote", fake(a,b)"#"##,
    ] {
        let prefix = "send(before,";
        let source = format!("{prefix}{literal},after)");
        let following = prefix.len() + literal.len() + 1;
        let candidates: Vec<_> = code_breaks(&source)
            .into_iter()
            .filter_map(|(point, _)| (!point.mandatory).then_some(point.next))
            .collect();
        assert_eq!(candidates, [prefix.len(), following]);
        let index = CodeWrapIndex::new(source.clone());
        let utf16 = |byte| source[..byte].encode_utf16().count();
        assert_eq!(index.window_end(utf16(following - 2)), Some(prefix.len()));
        assert_eq!(index.window_end(utf16(following)), Some(utf16(following)));
        let rows = index
            .wrap_window(
                0..utf16(source.len()),
                policy(Strategy::Balanced, 16),
                |byte| Some(source[..byte].chars().count() as u32),
            )
            .unwrap();
        assert!(
            rows.iter()
                .any(|row| source[row.text.clone()].contains(literal))
        );
    }

    let typing = r###"send(first,r##"quote "#, fake(a,b).chain"###;
    let candidates = code_breaks(typing);
    assert_eq!(candidates.len(), 2);
    assert_eq!(candidates[0].0.next, "send(first,".len());
    assert!(candidates[1].0.mandatory);
}
#[test]
fn csharp_literals_keep_internal_tokens_intact_and_resume_at_separators() {
    for literal in [
        r#"@"C:\temp\""#,
        r#"@"C:\prefix\""quoted, .member"" 🐝 text""#,
        r#"$@"path {name}\ trailing ""quoted, .member"" ""#,
        r#"@$"path {name}\ trailing ""quoted, .member"" ""#,
        r#""""quoted "part, .member" // literal \""""#,
        r#"""""nested """part, .member""" // literal \"""""#,
    ] {
        let prefix = "send(head, ";
        let source = format!("{prefix}{literal}, after).tail()");
        let start = prefix.len();
        let end = start + literal.len();
        let points = code_breaks(&source);
        assert!(
            points
                .iter()
                .all(|(point, _)| { point.mandatory || point.next <= start || point.end >= end }),
            "break inside {literal}"
        );
        assert!(
            points
                .iter()
                .any(|(point, cost)| *cost == 0 && point.end == end + 1),
            "did not resume after {literal}"
        );
        assert!(
            points
                .iter()
                .any(|(point, cost)| { *cost == 8 && source[point.next..].starts_with(".tail") })
        );
        let index = CodeWrapIndex::new(source.clone());
        let before_end = source[..end].encode_utf16().count() - 1;
        assert_eq!(
            index.window_end(before_end),
            Some(prefix.encode_utf16().count())
        );
    }
}

#[test]
fn csharp_interpolations_keep_nested_expression_quotes_intact() {
    for literal in [
        r#"$"Result {Render("inner, .member", "}")} tail""#,
        r#"$@"Result {Render("inner, .member", "}")} tail""#,
        r#"@$"{{literal}} {(name == "x, .member" ? "yes" : "no")} tail""#,
        r#"$"Value {Render($@"Nested {Render("inner, .member", "}")}", "")} tail""#,
        r#"$@"Value {new { Label = "}" }.Label /* comment } , .member */} tail""#,
        r#"$@"Value {(global::System.Char.ToString('}')),8} {42:00.00} tail""#,
        r#"$"Value {Render("""nested "inner, .member" """, "")} tail""#,
        r#"$"""Value {Render("""inner, .member and }""", "")} end""""#,
        r#"$$"""literal {", .member"} {{{Render("inner, .member", "}")}}} end""""#,
        r#"$$""""literal """ triple quote {{Render("inner, .member", "}")}} end"""""#,
        r#"$$"""Value {{42,8:00.00}} and {{new { Label = "}" }.Label}} end""""#,
        r#"$"""Value {Render($$"""inner {{Render("nested, .member", "}")}}""", "")} end""""#,
    ] {
        let prefix = "send(head, ";
        let source = format!("{prefix}{literal}, after).tail()");
        let start = prefix.len();
        let end = start + literal.len();
        let points = code_breaks(&source);
        assert!(
            points
                .iter()
                .all(|(point, _)| { point.mandatory || point.next <= start || point.end >= end }),
            "break inside {literal}"
        );
        assert!(
            points
                .iter()
                .any(|(point, cost)| *cost == 0 && point.end == end + 1),
            "did not resume after {literal}"
        );
        let index = CodeWrapIndex::new(source.clone());
        let through_literal = source[..end].encode_utf16().count();
        assert_eq!(
            index.window_end(through_literal - 1),
            Some(prefix.encode_utf16().count())
        );
    }
}

#[test]
fn csharp_unfinished_interpolation_keeps_its_nested_expression_closed_to_wrapping() {
    let prefix = "send(head, ";
    for literal in [
        r#"$@"{Render("inner, .member", "") + another, more"#,
        r#"$"Open {Render("has a }", "") // comment, ) .member"#,
        r#"$$"""Open {{Render("""inner, .member""", "") + another, more"#,
        r#"$$"""Open {{42:00.00} still, .format"#,
    ] {
        let source = format!("{prefix}{literal}");
        assert!(
            code_breaks(&source)
                .iter()
                .all(|(point, _)| point.mandatory || point.next <= prefix.len())
        );
    }
}

#[test]
fn empty_triple_quote_keeps_following_separators() {
    let literal = "\"".repeat(6);
    let source = format!("call(head, {literal}, after).tail()");
    let points = code_breaks(&source);
    assert!(
        points
            .iter()
            .any(|(point, _)| source[point.next..].starts_with("after"))
    );
}

#[test]
fn csharp_unfinished_verbatim_and_raw_literals_have_no_internal_breaks() {
    let prefix = "send(head, ";
    for literal in [
        r#"@"C:\temp\ \""Unfinished, .member"#,
        r#""""unfinished "part, .member" // still literal"#,
    ] {
        let source = format!("{prefix}{literal}");
        let points = code_breaks(&source);
        assert!(
            points
                .iter()
                .all(|(point, _)| point.mandatory || point.next <= prefix.len())
        );
        assert!(points.iter().any(|(point, _)| point.next == prefix.len()));
    }
}

#[test]
fn prefers_outer_arguments_and_resumes_after_inline_block_comments() {
    let source = "send(first, combine(α,β), /* ,, { ( */ tail, last)";
    let candidates = code_breaks(source);
    let cost_after = |suffix: &str| {
        candidates
            .iter()
            .find(|(point, _)| source[..point.end].ends_with(suffix))
            .map(|(_, cost)| *cost)
    };
    assert_eq!(cost_after("first,"), Some(0));
    assert_eq!(cost_after("α,"), Some(24));
    assert_eq!(cost_after("β),"), Some(0));
    assert_eq!(cost_after("tail,"), Some(0));
    let comment = source.find("/*").unwrap()..source.find("*/").unwrap() + 2;
    assert!(
        candidates
            .iter()
            .all(|(point, _)| !comment.contains(&point.end))
    );

    let source = "send(first, /* α, β";
    let comment = source.find("/*").unwrap();
    assert!(
        code_breaks(source)
            .iter()
            .all(|(point, _)| point.mandatory || point.end < comment)
    );
}

#[test]
fn keeps_a_nested_call_together_when_it_fits_on_the_continuation() {
    let source = "send(first_thing, combine(aa, bb), last)";
    let options = Options {
        continuation_indent: 2,
        ..policy(Strategy::Balanced, 29)
    };
    let rows = |use_costs| {
        let candidates = code_breaks(source)
            .into_iter()
            .map(|(location, weight)| MeasuredBreak {
                end_width: location.end as u32,
                next_width: location.next as u32,
                penalty: if use_costs {
                    options.width.pow(2) * weight / 100
                } else {
                    0
                },
                location,
            })
            .collect::<Vec<_>>();
        wrap(source, &candidates, options)
            .unwrap()
            .into_iter()
            .map(|row| &source[row.text])
            .collect::<Vec<_>>()
    };
    assert_eq!(rows(false), ["send(first_thing, combine(aa,", "bb), last)"]);
    assert_eq!(rows(true), ["send(first_thing,", "combine(aa, bb), last)"]);
}

fn measured(source: &str) -> Vec<MeasuredBreak> {
    prose_breaks(source)
        .filter(|point| point.next != 0)
        .map(|location| MeasuredBreak {
            end_width: source[..location.end].chars().count() as u32,
            next_width: source[..location.next].chars().count() as u32,
            location,
            penalty: 0,
        })
        .collect()
}

fn policy(strategy: Strategy, width: u32) -> Options {
    Options {
        width,
        continuation_indent: 0,
        strategy,
    }
}

#[test]
fn balances_intermediate_prose_rows() {
    let source = "aa bb cc dddd eeeeee";
    let candidates = measured(source);
    let lines = |strategy| {
        wrap(source, &candidates, policy(strategy, 10))
            .unwrap()
            .into_iter()
            .map(|row| &source[row.text])
            .collect::<Vec<_>>()
    };
    assert_eq!(lines(Strategy::FirstFit), ["aa bb cc", "dddd", "eeeeee"]);
    assert_eq!(lines(Strategy::Balanced), ["aa bb", "cc dddd", "eeeeee"]);
}

#[test]
fn balanced_layout_can_span_dense_rows_after_a_hard_break() {
    let source = format!("題\n{}", "語".repeat(300));
    let candidates = measured(&source);
    let options = Options {
        continuation_indent: 2,
        ..policy(Strategy::Balanced, 200)
    };
    let rows = wrap(&source, &candidates, options).unwrap();
    assert_eq!(
        rows.iter()
            .map(|row| (source[row.text.clone()].chars().count(), row.indent))
            .collect::<Vec<_>>(),
        [(1, 0), (198, 2), (102, 2)]
    );
    assert_eq!(rows[0].next, "題\n".len());
    assert_eq!(rows.last().unwrap().next, source.len());
}

#[test]
fn dense_rows_choose_a_break_beyond_the_old_lookback_when_first_fit_is_costly() {
    let source = "語".repeat(300);
    let mut breaks = measured(&source);
    breaks[199].penalty = 5_000;
    let rows = wrap(&source, &breaks, policy(Strategy::Balanced, 200)).unwrap();
    assert_eq!(
        rows.into_iter().map(|row| row.next).collect::<Vec<_>>(),
        [199 * "語".len(), source.len()]
    );
}

#[test]
fn exact_balancing_matches_exhaustive_search_with_penalties_and_equal_advances() {
    let mut seed = 0x982f_3b1du32;
    let mut sample = |bound| {
        seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
        (seed >> 8) % bound
    };
    for trial in 0..200 {
        let dense = trial % 5 == 0;
        let size = if dense { 400 } else { 12 + trial };
        let source = "a ".repeat(size);
        let width = 1 + sample(if dense { 500 } else { 120 });
        let indent = sample(if dense { width.min(6) } else { width });
        let mut advance = 0;
        let breaks = (0..size)
            .map(|index| {
                let end_width = advance + sample(if dense { 3 } else { 10 });
                advance = end_width + sample(3);
                MeasuredBreak {
                    location: Break {
                        end: index * 2 + 1,
                        next: index * 2 + 2,
                        mandatory: index + 1 == size,
                    },
                    end_width,
                    next_width: advance,
                    penalty: sample(50),
                }
            })
            .collect::<Vec<_>>();

        let mut best = vec![(0u128, 0usize)];
        for to in 1..=size {
            let mut winner = (u128::MAX, to - 1);
            for from in 0..to {
                let room = if from == 0 { width } else { width - indent };
                let start = if from == 0 {
                    0
                } else {
                    breaks[from - 1].next_width
                };
                let used = breaks[to - 1].end_width - start;
                if used > room && to - from > 1 {
                    continue;
                }
                let slack = u128::from(room.abs_diff(used));
                let charge = if to == size {
                    if used > room { slack * slack } else { 0 }
                } else {
                    slack * slack + u128::from(breaks[to - 1].penalty)
                };
                winner = winner.min((best[from].0 + charge, from));
            }
            best.push(winner);
        }
        let mut expected = Vec::new();
        let mut cursor = size;
        while cursor > 0 {
            expected.push(breaks[cursor - 1].location.next);
            cursor = best[cursor].1;
        }
        expected.reverse();
        let actual = wrap(
            &source,
            &breaks,
            Options {
                width,
                continuation_indent: indent,
                strategy: Strategy::Balanced,
            },
        )
        .unwrap()
        .into_iter()
        .map(|row| row.next)
        .collect::<Vec<_>>();
        assert_eq!(
            actual, expected,
            "trial {trial}, width {width}, indent {indent}"
        );
    }
}
#[test]
fn supports_syntax_penalties_and_visual_continuation_indent() {
    let code = "call(alpha, beta + gamma)";
    let candidates =
        [(11, 12, 0), (18, 19, 200), (25, 25, 0)].map(|(end, next, penalty)| MeasuredBreak {
            location: Break {
                end,
                next,
                mandatory: next == code.len(),
            },
            end_width: end as u32,
            next_width: next as u32,
            penalty,
        });
    let lines = wrap(
        code,
        &candidates,
        Options {
            width: 20,
            continuation_indent: 2,
            strategy: Strategy::Balanced,
        },
    )
    .unwrap();
    assert_eq!(lines.len(), 2);
    assert_eq!(
        (&code[lines[0].text.clone()], lines[0].indent),
        ("call(alpha,", 0)
    );
    assert_eq!(
        (&code[lines[1].text.clone()], lines[1].indent),
        ("beta + gamma)", 2)
    );
}

#[test]
fn prose_trims_only_complete_whitespace_graphemes() {
    use unicode_segmentation::UnicodeSegmentation;

    let source = "alpha \u{600}   \r\nnext \u{600} ";
    let mut boundaries: Vec<_> = source
        .grapheme_indices(true)
        .map(|(byte, _)| byte)
        .collect();
    boundaries.push(source.len());
    let advance = |byte| {
        boundaries
            .binary_search(&byte)
            .ok()
            .map(|width| width as u32)
    };
    let lines = measure_prose_and_wrap(source, policy(Strategy::Balanced, 12), advance).unwrap();
    assert_eq!(lines.len(), 2);
    assert_eq!(&source[lines[0].text.clone()], "alpha \u{600} ");
    assert_eq!(&source[lines[0].text.end..lines[0].next], "  \r\n");
    assert_eq!(lines[1].text.start, lines[0].next);
    assert_eq!(&source[lines[1].text.clone()], "next \u{600} ");
    assert_eq!(lines[1].next, source.len());
}

#[test]
fn preserves_unicode_breaks_and_indivisible_items() {
    let source = "é🐝\r\n\r\nlong_identifier\r\n終";
    let lines = wrap(source, &measured(source), policy(Strategy::Balanced, 3)).unwrap();
    assert_eq!(
        lines
            .iter()
            .map(|line| &source[line.text.clone()])
            .collect::<Vec<_>>(),
        ["é🐝", "", "long_identifier", "終"]
    );
    let mut byte = 0;
    for line in lines {
        assert_eq!(line.text.start, byte);
        byte = line.next;
    }
    assert_eq!(byte, source.len());
    assert_eq!(
        wrap("", &[], policy(Strategy::FirstFit, 10)).unwrap()[0].text,
        0..0
    );
}

#[test]
fn rejects_offsets_inside_a_scalar_and_hidden_non_whitespace() {
    let mut bad = measured("🐝!");
    bad[0].location.end = 1;
    assert_eq!(
        wrap("🐝!", &bad, policy(Strategy::Balanced, 5)),
        Err(WrapError::InvalidBreaks)
    );
    let mut bad = measured("abc");
    bad[0].location.end = 1;
    assert_eq!(
        wrap("abc", &bad, policy(Strategy::Balanced, 5)),
        Err(WrapError::InvalidBreaks)
    );
}

#[test]
fn preserves_the_extra_width_of_the_first_row() {
    let source = "aa bb cc dd";
    let result = wrap(
        source,
        &measured(source),
        Options {
            width: 8,
            continuation_indent: 4,
            strategy: Strategy::Balanced,
        },
    )
    .unwrap();
    assert_eq!(&source[result[0].text.clone()], "aa bb cc");
    assert_eq!(&source[result[1].text.clone()], "dd");
}
</wrap:copy>

## Verify a visual row across an authored break

The paragraph witness lays out a row containing an authored CRLF, maps it
back to the original text and checks that a later explicit break remains
mandatory. Mixed newline and Unicode cases check the two offset directions.

<wrap:copy id="editor-wrap-paragraph-witness">
#[test]
fn balances_a_paragraph_across_its_authored_lines() {
    let source = "aa bb cc\r\ndddd eeeeee\r\nnext line";
    let paragraph = ProseParagraph::new(source, &[8]).unwrap();
    let text = paragraph.text();
    assert_eq!(text, "aa bb cc dddd eeeeee\r\nnext line");
    let candidates = measured(text);
    let rows = wrap(text, &candidates, policy(Strategy::Balanced, 10)).unwrap();
    assert_eq!(
        rows.iter()
            .map(|row| &text[row.text.clone()])
            .collect::<Vec<_>>(),
        ["aa bb", "cc dddd", "eeeeee", "next line"],
    );
    let row = &rows[1];
    let start = paragraph.source_offset(row.text.start).unwrap();
    let end = paragraph.source_offset(row.text.end).unwrap();
    assert_eq!(&source[start..end], "cc\r\ndddd");
    let mut consumed = 0;
    for row in rows {
        assert_eq!(paragraph.source_offset(row.text.start), Some(consumed));
        consumed = paragraph.source_offset(row.next).unwrap();
    }
    assert_eq!(consumed, source.len());
}

#[test]
fn maps_soft_endings_and_unicode_boundaries_in_both_directions() {
    let source = "é\r\n🐝\n終\rλ\r\n!";
    let paragraph = ProseParagraph::new(source, &[2, 8, 12, 15]).unwrap();
    assert_eq!(paragraph.text(), "é 🐝 終 λ !");
    for offset in 0..=source.len() {
        if source.is_char_boundary(offset) && ![3, 16].contains(&offset) {
            let display = paragraph.display_offset(offset).unwrap();
            assert_eq!(paragraph.source_offset(display), Some(offset));
        } else {
            assert_eq!(paragraph.display_offset(offset), None);
        }
    }
    assert_eq!(paragraph.display_offset(source.len() + 1), None);
    assert_eq!(paragraph.source_offset(1), None);
    assert_eq!(paragraph.source_offset(paragraph.text().len() + 1), None);
    for invalid in [&[3][..], &[1], &[2, 2], &[8, 2], &[usize::MAX]] {
        assert!(ProseParagraph::new(source, invalid).is_err());
    }
}
</wrap:copy>

## Return measured wrap rows through the host ABI

For prose, the layout engine enumerates Unicode break positions and asks the
host for widths at those byte boundaries. The host can use its platform
shaper. Code hosts can pass their measured candidates and penalties directly.
The result owns the visual rows and retains no source or callback pointers.
For paragraphs, the projection owns a display slice long enough for the
host to shape it and use `hick_editor_wrap_prose`. Translate those row
coordinates before applying a source selection, edit, or copy operation.

Keep the ordinary word layout for every row that fits. For an overflowing
prose row, ask for additional advances at extended grapheme boundaries and
split it greedily. This keeps emoji sequences and combining marks together.
The last piece consumes the original trailing space or hard ending. An
overwide grapheme can occupy a row by itself. A host that cannot measure an
extra boundary keeps the original row. Code and measured candidates retain
the break opportunities supplied by their syntax rules or caller.

Index code breaks across the authored region before asking a host to measure
windows. Every window starts and ends at an indexed boundary. The scanner
keeps one lexical context across the line, so punctuation in a string or
comment never becomes a break at a window edge. Reuse the code costs and
the first window's continuation indent when measuring later windows.
In an ASCII line, byte positions already equal UTF-16 offsets. In a mixed
line, count UTF-16 units between accepted breaks. Rely on the same grapheme
checks as direct wrapping. Long literal and comment bodies can contain
Unicode without paying for a grapheme walk through every character.
Native layout can mount a slice whose edges fall inside a lexical run.
Index both ends of each break in UTF-16 so the host can receive a clipped
run without rescanning it or moving its window to a legal wrap point.

<wrap:copy id="editor-wrap-ffi">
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
</wrap:copy>

<wrap:file path="crates/hick-editor/src/wrapping.rs"><wrap:paste select="#editor-wrap-candidates"/><wrap:paste select="#editor-wrap-paragraph"/><wrap:paste select="#editor-wrap-search"/><wrap:paste select="#editor-wrap-ffi"/></wrap:file>
<wrap:file path="crates/hick-editor/tests/wrapping.rs"><wrap:paste select="#editor-wrap-witness"/><wrap:paste select="#editor-wrap-paragraph-witness"/></wrap:file>
</wrap:doc>
