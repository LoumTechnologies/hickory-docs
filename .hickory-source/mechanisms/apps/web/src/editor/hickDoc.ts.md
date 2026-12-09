<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/editor/hickDoc.ts

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-c2f7bc821e36"></a>
## `apps/web/src/editor/hickDoc.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [A Fence Becomes A Cell That Runs](../../../../../guarantees/authoring/a-fence-becomes-a-cell-that-runs/contract.md), [A Generated Picture Shows As A Picture](../../../../../guarantees/authoring/a-generated-picture-shows-as-a-picture/contract.md), [Markdown Quotes And Task Lists Are Read As Prose](../../../../../guarantees/authoring/markdown-quotes-and-task-lists-are-read-as-prose/contract.md), [Document-View Styling Never Mutates the Source](../../../../../guarantees/language/document-view-decorations-never-mutate-source/contract.md), [The Editor Reads A Document With The Parser The Server Uses](../../../../../guarantees/language/the-editor-reads-with-the-parser-the-server-uses/contract.md).

<a id="f-c2f7bc821e36-HickTag"></a>
### `HickTag`

Structure of a .md source for the Typora-style Document view: which
tags and blocks are where, plus the markdown prose scan the decorations
need.
The tags and blocks come from `hick-lang` itself, running as WebAssembly
(see hickLang.ts) — the same parser `hick run` uses, so the editor cannot
disagree with the server about what is structure. The no-escaping
invariant is the parser's: ONLY namespace-prefixed tags are structure, and
every other character — raw `<`, `>`, `&`, `<div>` — is text, byte for
byte. The parse is lenient and never throws: an unclosed block extends to
the end of the document, a stray closer is text, and a tag that does not
parse is text from its `<` onward. What a strict parse would have refused
is reported in `error` beside the structure it drew anyway.
The markdown scan (headings, quotes, tasks, inline marks) stays here: it is
about prose, not about hick, and the language has no opinion on it.

<storycode:copy id="f-c2f7bc821e36-HickTag">
// Structure of a .md source for the Typora-style Document view: which
// tags and blocks are where, plus the markdown prose scan the decorations
// need.
//
// The tags and blocks come from `hick-lang` itself, running as WebAssembly
// (see hickLang.ts) — the same parser `hick run` uses, so the editor cannot
// disagree with the server about what is structure. The no-escaping
// invariant is the parser's: ONLY namespace-prefixed tags are structure, and
// every other character — raw `<`, `>`, `&`, `<div>` — is text, byte for
// byte. The parse is lenient and never throws: an unclosed block extends to
// the end of the document, a stray closer is text, and a tag that does not
// parse is text from its `<` onward. What a strict parse would have refused
// is reported in `error` beside the structure it drew anyway.
//
// The markdown scan (headings, quotes, tasks, inline marks) stays here: it is
// about prose, not about hick, and the language has no opinion on it.

import { languageFromPath, normalizeLanguage } from "./languages";
import { findFileReferences, findLinks, inlineCodePattern, type MdLink } from "../lib/mdLinks";
import { markdownLanguage } from "@codemirror/lang-markdown";
import type { LanguageId } from "./languages";
import { hickLangReady, rawStructure } from "./hickLang";

export interface HickTag {
  from: number;
  to: number;
  /** Tag name without the `hick:` prefix, e.g. "exec". */
  name: string;
  closing: boolean;
  selfClosing: boolean;
  attrs: Record<string, string>;
  /** Where each attribute NAME sits in the source, for chrome styling. */
  attrNames: { from: number; to: number }[];
}

</storycode:copy>
<a id="f-c2f7bc821e36-HickBlock"></a>
### `HickBlock`

<storycode:copy id="f-c2f7bc821e36-HickBlock">
export interface HickBlock {
  /** Tag name without prefix ("exec", "file", "copy", …). */
  name: string;
  from: number;
  to: number;
  open: HickTag;
  /** Missing when the block is unclosed (runs to end of doc). */
  close?: HickTag;
  attrs: Record<string, string>;
  /** Content range between open and close tag (equal when self-closing). */
  contentFrom: number;
  contentTo: number;
}

</storycode:copy>
<a id="f-c2f7bc821e36-Heading"></a>
### `Heading`

<storycode:copy id="f-c2f7bc821e36-Heading">
export interface Heading {
  level: number;
  /** Whole line range. */
  from: number;
  to: number;
  /** The `#…# ` marker (including the trailing space). */
  markFrom: number;
  markTo: number;
}

</storycode:copy>
<a id="f-c2f7bc821e36-QuoteLine"></a>
### `QuoteLine`

One line of a `>` block quote. Quotes are scanned per LINE rather than
per paragraph: the decoration that tints a quote is a line decoration, and
a reader who splits a quote in half wants both halves to stay quoted while
they type — which per-paragraph grouping would fight.

<storycode:copy id="f-c2f7bc821e36-QuoteLine">
/** One line of a `>` block quote. Quotes are scanned per LINE rather than
 * per paragraph: the decoration that tints a quote is a line decoration, and
 * a reader who splits a quote in half wants both halves to stay quoted while
 * they type — which per-paragraph grouping would fight. */
export interface ProseLine { from: number; to: number; quote?: { from: number; to: number } }

export interface ListMarker extends ProseLine { markFrom: number; markTo: number; label: string }

export interface QuoteLine {
  quote: { from: number; to: number };
  /** Whole line range. */
  from: number;
  to: number;
  /** How many `>` markers open the line; nesting tints deeper. */
  depth: number;
  /** The `> > ` marker run, trailing space included. */
  markFrom: number;
  markTo: number;
}

</storycode:copy>
<a id="f-c2f7bc821e36-TaskItem"></a>
### `TaskItem`

<storycode:copy id="f-c2f7bc821e36-TaskItem">
/** A `- [ ]` / `- [x]` task-list item. */
export interface TaskItem extends ProseLine {
  /** Whole line range. */
  from: number;
  to: number;
  checked: boolean;
  /** The three-character box, brackets included — what a click replaces. */
  boxFrom: number;
  boxTo: number;
}

</storycode:copy>
<a id="f-c2f7bc821e36-InlineMark"></a>
### `InlineMark`

<storycode:copy id="f-c2f7bc821e36-InlineMark">
export interface InlineMark {
  kind: "strong" | "em" | "code";
  /** Content (between the delimiters). */
  from: number;
  to: number;
  /** Delimiter ranges (before and after the content). */
  openFrom: number;
  openTo: number;
  closeFrom: number;
  closeTo: number;
}

</storycode:copy>
<a id="f-c2f7bc821e36-HickDocStructure"></a>
### `HickDocStructure`

<storycode:copy id="f-c2f7bc821e36-HickDocStructure">
export interface HickDocStructure {
  tags: HickTag[];
  blocks: HickBlock[];
  headings: Heading[];
  inline: InlineMark[];
  quotes: QuoteLine[];
  lists: ListMarker[];
  tasks: TaskItem[];
  /** The namespace prefix the document binds — `hick` unless a root element
   * rebinds it. */
  prefix: string;
  /** The first thing `hick run` would refuse about this document, or
   * undefined when it is well formed. The structure above is drawn either
   * way. */
  error?: string;
}

</storycode:copy>
<a id="f-c2f7bc821e36-byteToUnit"></a>
### `byteToUnit`

Byte offset → UTF-16 index for `text`. Identity for ASCII; otherwise one
table built per parse, because the structure holds hundreds of offsets
and each conversion would otherwise walk the string from the start.

<storycode:copy id="f-c2f7bc821e36-byteToUnit">
/**
 * Byte offset → UTF-16 index for `text`. Identity for ASCII; otherwise one
 * table built per parse, because the structure holds hundreds of offsets
 * and each conversion would otherwise walk the string from the start.
 */
function byteToUnit(text: string): (byte: number) => number {
  // eslint-disable-next-line no-control-regex
  if (!/[^\x00-\x7f]/.test(text)) return (b) => b;
  const table: number[] = [];
  let unit = 0;
  while (unit < text.length) {
    const cp = text.codePointAt(unit)!;
    const bytes = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    const units = cp < 0x10000 ? 1 : 2;
    for (let i = 0; i < bytes; i++) table.push(unit);
    unit += units;
  }
  table.push(text.length);
  return (b) => table[Math.min(b, table.length - 1)];
}

</storycode:copy>
<a id="f-c2f7bc821e36-attrNameRanges"></a>
### `attrNameRanges`

Where each attribute's name sits inside one tag's text. Styling only: the
parser has already decided what the attributes ARE; this finds the bytes
it read them from, in order, so the chrome can tint the names. A name the
scan cannot place (it never happens for a tag the parser accepted, but the
chrome must not throw) is skipped.

<storycode:copy id="f-c2f7bc821e36-attrNameRanges">
/**
 * Where each attribute's name sits inside one tag's text. Styling only: the
 * parser has already decided what the attributes ARE; this finds the bytes
 * it read them from, in order, so the chrome can tint the names. A name the
 * scan cannot place (it never happens for a tag the parser accepted, but the
 * chrome must not throw) is skipped.
 */
function attrNameRanges(
  text: string,
  from: number,
  to: number,
  name: string,
  attrs: [string, string][],
): { from: number; to: number }[] {
  const out: { from: number; to: number }[] = [];
  let cursor = text.indexOf(name, from) + name.length;
  for (const [attr] of attrs) {
    const at = text.indexOf(attr, cursor);
    if (at < 0 || at + attr.length > to) break;
    out.push({ from: at, to: at + attr.length });
    cursor = at + attr.length;
  }
  return out;
}

</storycode:copy>
<a id="f-c2f7bc821e36-parseStructure"></a>
### `parseStructure`

Tags and blocks of `text`, from the parser, in UTF-16 offsets.

<storycode:copy id="f-c2f7bc821e36-parseStructure">
/** Tags and blocks of `text`, from the parser, in UTF-16 offsets. */
export function parseStructure(text: string): {
  tags: HickTag[];
  blocks: HickBlock[];
  prefix: string;
  error?: string;
} {
  const raw = rawStructure(text);
  const at = byteToUnit(text);
  const tags: HickTag[] = raw.tags.map((t) => {
    const from = at(t.from);
    const to = at(t.to);
    return {
      from,
      to,
      name: t.name,
      closing: t.closing,
      selfClosing: t.self_closing,
      attrs: Object.fromEntries(t.attrs),
      attrNames: attrNameRanges(text, from, to, t.name, t.attrs),
    };
  });
  const tagAt = new Map(tags.map((t) => [t.from, t]));
  const blocks: HickBlock[] = raw.blocks.map((b) => {
    const from = at(b.from);
    const contentTo = at(b.content_to);
    const open = tagAt.get(from)!;
    return {
      name: b.name,
      from,
      to: at(b.to),
      open,
      close: b.closed ? tagAt.get(contentTo) : undefined,
      attrs: open.attrs,
      contentFrom: at(b.content_from),
      contentTo,
    };
  });
  return { tags, blocks, prefix: raw.prefix, error: raw.error ?? undefined };
}

</storycode:copy>
<a id="f-c2f7bc821e36-PROSE_CONTAINERS"></a>
### `PROSE_CONTAINERS`

Elements whose content is PROSE — markdown styling applies inside them.
Everything else (exec commands, file bodies, copy/cut fragments, expect
output, …) is verbatim payload that markdown must not touch. `doc` is the
whole-document wrapper, `when` gates prose sections, and session elements
hold conversational prose.

<storycode:copy id="f-c2f7bc821e36-PROSE_CONTAINERS">
/**
 * Elements whose content is PROSE — markdown styling applies inside them.
 * Everything else (exec commands, file bodies, copy/cut fragments, expect
 * output, …) is verbatim payload that markdown must not touch. `doc` is the
 * whole-document wrapper, `when` gates prose sections, and session elements
 * hold conversational prose.
 */
const PROSE_CONTAINERS = new Set([
  "doc",
  "when",
  "session",
  "user",
  "assistant",
  "observation",
]);

</storycode:copy>
<a id="f-c2f7bc821e36-verbatimRanges"></a>
### `verbatimRanges`

Ranges whose content is verbatim (exec commands, file bodies, copy slots) —
markdown styling must not apply inside them. Prose containers (doc, when,
session, …) are excluded so nested prose still styles; their verbatim
children contribute their own ranges.

<storycode:copy id="f-c2f7bc821e36-verbatimRanges">
/** Ranges whose content is verbatim (exec commands, file bodies, copy slots) —
 * markdown styling must not apply inside them. Prose containers (doc, when,
 * session, …) are excluded so nested prose still styles; their verbatim
 * children contribute their own ranges. */
export function verbatimRanges(blocks: HickBlock[]): [number, number][] {
  const ranges: [number, number][] = [];
  for (const b of blocks) {
    if (PROSE_CONTAINERS.has(b.name)) continue;
    if (b.contentTo > b.contentFrom) ranges.push([b.contentFrom, b.contentTo]);
  }
  ranges.sort((a, b) => a[0] - b[0]);
  return ranges;
}

</storycode:copy>
<a id="f-c2f7bc821e36-inRanges"></a>
### `inRanges`

<storycode:copy id="f-c2f7bc821e36-inRanges">
function inRanges(pos: number, ranges: [number, number][]): boolean {
  for (const [from, to] of ranges) {
    if (pos >= from && pos < to) return true;
    if (from > pos) break;
  }
  return false;
}

</storycode:copy>
<a id="f-c2f7bc821e36-HEADING_RE"></a>
### `HEADING_RE`

<storycode:copy id="f-c2f7bc821e36-HEADING_RE">
const HEADING_RE = /^(#{1,6})[ \t]+\S?/;
</storycode:copy>
<a id="f-c2f7bc821e36-QUOTE_RE"></a>
### `QUOTE_RE`

A quote prefix is one or more `>`, each allowed one space after it. Up to
three leading spaces, the same indent CommonMark lets any block start with.

<storycode:copy id="f-c2f7bc821e36-QUOTE_RE">
// A quote prefix is one or more `>`, each allowed one space after it. Up to
// three leading spaces, the same indent CommonMark lets any block start with.
const QUOTE_RE = /^ {0,3}(?:>[ \t]?)+/;
</storycode:copy>
<a id="f-c2f7bc821e36-TASK_RE"></a>
### `TASK_RE`

A task box belongs to a list item, so the bullet is part of the match: a
bare `[ ]` in prose is text about brackets, not a checkbox.

<storycode:copy id="f-c2f7bc821e36-TASK_RE">
// A task box belongs to a list item, so the bullet is part of the match: a
// bare `[ ]` in prose is text about brackets, not a checkbox.
const LIST_RE = /^( *)([-*+]|[0-9]{1,9}[.)])(?=[ \t]|$)[ \t]*/;
const TASK_RE = /^\[([ xX])\](?=[ \t]|$)/;
const FENCE_RE = /^ {0,3}(`{3,}|~{3,})(.*)$/;
const THEMATIC_BREAK_RE = /^ {0,3}(?:(?:-[ \t]*){3,}|(?:\*[ \t]*){3,}|(?:_[ \t]*){3,})\r?$/;
</storycode:copy>
<a id="f-c2f7bc821e36-CODE_RE"></a>
### `CODE_RE`

Inline code first (it suppresses other marks inside), then strong, then em.

<storycode:copy id="f-c2f7bc821e36-CODE_RE">
// Inline code first (it suppresses other marks inside), then strong, then em.
const CODE_RE = inlineCodePattern();
</storycode:copy>
<a id="f-c2f7bc821e36-STRONG_RE"></a>
### `STRONG_RE`

<storycode:copy id="f-c2f7bc821e36-STRONG_RE">
const STRONG_RE = /\*\*([^*\n]+)\*\*|__([^_\n]+)__/g;
</storycode:copy>
<a id="f-c2f7bc821e36-EM_RE"></a>
### `EM_RE`

Emphasis content may not start or end with whitespace (so `2 * 3 * 4` in
prose never turns into italics).

<storycode:copy id="f-c2f7bc821e36-EM_RE">
// Emphasis content may not start or end with whitespace (so `2 * 3 * 4` in
// prose never turns into italics).
const EM_RE =
  /(?<![*\w])\*([^\s*][^*\n]*?[^\s*]|[^\s*])\*(?![*\w])|(?<![_\w])_([^\s_][^_\n]*?[^\s_]|[^\s_])_(?![_\w])/g;

</storycode:copy>
<a id="f-c2f7bc821e36-scanInline"></a>
### `scanInline`

<storycode:copy id="f-c2f7bc821e36-scanInline">
function scanInline(
  text: string,
  lineFrom: number,
  out: InlineMark[],
  tagRanges: [number, number][],
) {
  const taken: [number, number][] = [];
  const overlapsTaken = (from: number, to: number) =>
    taken.some(([f, t]) => from < t && to > f) ||
    tagRanges.some(([f, t]) => lineFrom + from < t && lineFrom + to > f);

  const scan = (re: RegExp, kind: InlineMark["kind"], markLen: number) => {
    re.lastIndex = 0;
    let m: RegExpExecArray | null;
    while ((m = re.exec(text)) !== null) {
      const from = m.index;
      const to = m.index + m[0].length;
      if (overlapsTaken(from, to)) continue;
      taken.push([from, to]);
      out.push({
        kind,
        from: lineFrom + from + markLen,
        to: lineFrom + to - markLen,
        openFrom: lineFrom + from,
        openTo: lineFrom + from + markLen,
        closeFrom: lineFrom + to - markLen,
        closeTo: lineFrom + to,
      });
    }
  };
  scan(CODE_RE, "code", 1);
  scan(STRONG_RE, "strong", 2);
  scan(EM_RE, "em", 1);
}

</storycode:copy>
<a id="f-c2f7bc821e36-scanMarkdownProse"></a>
### `scanMarkdownProse`

The markdown prose scan: headings + inline marks over every line that is
not inside a `verbatim` range. Shared between the .md document parse
(verbatim = exec/file/fragment payloads, tagRanges = hick tags) and the
plain-markdown styling used by the output panes (see markdownStyling.ts),
which passes fenced-code ranges as verbatim and no tag ranges.

Metadata comments and scalar markers must not become Markdown headings or
emphasis. Recognize a leading delimiter pair before scanning prose, without
requiring valid YAML: highlighting and provider diagnostics must survive syntax
errors. The editor recognizes this presentation boundary independently of the
compiler's smaller configuration subset. Match the LSP projection's BOM, CRLF
and closing-marker rules, and leave an unmatched horizontal rule as prose.

<storycode:copy id="yaml-frontmatter-boundary">
export function yamlFrontmatter(text: string): { from: number; to: number; end: number } | null {
  const opening = /^(?:\uFEFF)?---[ \t]*\r?\n/.exec(text);
  if (!opening) return null;
  const from = opening[0].length;
  const closing = /^(?:---|\.\.\.)[ \t]*(?:\r?\n|$)/m.exec(text.slice(from));
  return closing ? { from, to: from + closing.index, end: from + closing.index + closing[0].length } : null;
}


</storycode:copy>

Start prose after the complete metadata block so YAML collection items stay
literal. Consecutive quote prefixes share a block range while keeping their
individual marker offsets for Copy. Inside a quoted code fence, retain the
quote markers for the outer presentation and skip list and emphasis styling.

<storycode:copy id="f-c2f7bc821e36-scanMarkdownProse">
/**
 * The markdown prose scan: headings + inline marks over every line that is
 * not inside a `verbatim` range. Shared between the .md document parse
 * (verbatim = exec/file/fragment payloads, tagRanges = hick tags) and the
 * plain-markdown styling used by the output panes (see markdownStyling.ts),
 * which leaves the verbatim and tag ranges empty. This scan handles Markdown fences.
 */
export function scanMarkdownProse(
  text: string,
  verbatim: [number, number][],
  tagRanges: [number, number][],
): { headings: Heading[]; inline: InlineMark[]; quotes: QuoteLine[]; lists: ListMarker[]; tasks: TaskItem[] } {
  const headings: Heading[] = [];
  const inline: InlineMark[] = [];
  const quotes: QuoteLine[] = [];
  const tasks: TaskItem[] = [];
  const lists: ListMarker[] = [];
  let quote: QuoteLine["quote"] | undefined;
  let listIndent: number | undefined;
  let listEnd = -2;
  let fence: { marker: string; quote?: QuoteLine["quote"] } | undefined;
  const metadata = yamlFrontmatter(text);
  let lineFrom = metadata?.end ?? 0;
  while (lineFrom <= text.length) {
    let lineTo = text.indexOf("\n", lineFrom);
    if (lineTo < 0) lineTo = text.length;
    if (lineTo > lineFrom && !inRanges(lineFrom, verbatim)) {
      const line = text.slice(lineFrom, lineTo).replace(/\r$/, "");
      if (fence && !fence.quote) {
        const close = FENCE_RE.exec(line);
        if (close && !close[2].trim() && close[1].startsWith(fence.marker)) fence = undefined;
        lineFrom = lineTo + 1;
        continue;
      }
      // A quote prefix is stripped BEFORE anything else looks at the line, so
      // `> ## Heading` and `> - [x] done` are a heading and a task inside a
      // quote rather than three unrelated features refusing to compose. What
      // is left is scanned at `base`, its offset in the document.
      let content = line;
      let base = lineFrom;
      const q = QUOTE_RE.exec(line);
      if (q) {
        if (!quote || quote.to + 1 !== lineFrom) quote = { from: lineFrom, to: lineTo };
        quote.to = lineTo;
        quotes.push({
          quote,
          from: lineFrom,
          to: lineTo,
          depth: (q[0].match(/>/g) ?? []).length,
          markFrom: lineFrom,
          markTo: lineFrom + q[0].length,
        });
        content = line.slice(q[0].length);
        base = lineFrom + q[0].length;
      } else {
        quote = undefined;
      }
      // Only the quote prefix is presentation inside a quoted fence. The
      // fence body itself is literal, even when it starts with a list marker.
      if (fence && fence.quote !== quote) fence = undefined;
      const fenceMatch = FENCE_RE.exec(content);
      if (fence) {
        if (fenceMatch && !fenceMatch[2].trim() && fenceMatch[1].startsWith(fence.marker)) fence = undefined;
        lineFrom = lineTo + 1;
        continue;
      }
      if (fenceMatch && (fenceMatch[1][0] === "~" || !fenceMatch[2].includes("`"))) {
        fence = { marker: fenceMatch[1], quote };
        lineFrom = lineTo + 1;
        continue;
      }
      const h = HEADING_RE.exec(content);
      if (h) {
        const markEnd = content.length > h[1].length ? h[1].length + 1 : h[1].length;
        headings.push({
          level: h[1].length,
          from: lineFrom,
          to: lineTo,
          markFrom: base,
          markTo: base + markEnd,
        });
      } else {
        const list = LIST_RE.exec(content);
        if (list && list[1].length <= (listEnd + 1 === lineFrom ? (listIndent ?? -1) + 4 : 3) &&
            !THEMATIC_BREAK_RE.test(content)) {
          listIndent = list[1].length;
          listEnd = lineTo;
          const ordered = list[2].length > 1;
          const boxFrom = base + list[0].length;
          const task = TASK_RE.exec(content.slice(list[0].length));
          lists.push({
            from: lineFrom, to: lineTo, quote,
            markFrom: base + list[1].length, markTo: task && !ordered ? boxFrom : base + list[1].length + list[2].length,
            label: ordered ? list[2].slice(0, -1) + "." : task ? "" : "•",
          });
          if (task) tasks.push({ from: lineFrom, to: lineTo, quote, checked: task[1] !== " ", boxFrom, boxTo: boxFrom + 3 });
        } else {
          listIndent = undefined;
        }
        scanInline(content, base, inline, tagRanges);
      }
    }
    lineFrom = lineTo + 1;
  }
  inline.sort((a, b) => a.openFrom - b.openFrom);
  return { headings, inline, quotes, lists, tasks };
}

</storycode:copy>
<a id="f-c2f7bc821e36-parseHickDoc"></a>
### `parseHickDoc`

Full structure parse: the parser for tags and blocks, one line walk for
the prose. Linear in document size and run on every change; the view
layer only materialises decorations for visible ranges.

Markdown code spans can sit inside lists and quotes, and a draft can contain
an unfinished fence. Use the Markdown tree for those boundaries. Blank
structural tags and independently classified Hickory payloads before parsing so
a container opening cannot hide ordinary Markdown from the tree. The masking
preserves UTF-16 positions for native and browser projections.

<storycode:copy id="f-c2f7bc821e36-parseHickDoc">
/**
 * Full structure parse: the parser for tags and blocks, one line walk for
 * the prose. Linear in document size and run on every change; the view
 * layer only materialises decorations for visible ranges.
 */
export function parseHickDoc(text: string): HickDocStructure {
  const { tags, blocks, prefix, error } = parseStructure(text);
  const verbatim = verbatimRanges(blocks);
  const tagRanges: [number, number][] = tags.map((t) => [t.from, t.to]);
  const prose = scanMarkdownProse(text, verbatim, tagRanges);
  return { tags, blocks, ...prose, prefix, error };
}

/** Local file references share the literal exclusions of ordinary prose links. */
function maskMarkdownRanges(source: string, ranges: readonly (readonly [number, number])[]): string {
  if (!ranges.length) return source;
  const masked = source.split("");
  for (const [from, to] of ranges) {
    for (let i = from; i < to; i++) if (masked[i] !== "\n" && masked[i] !== "\r") masked[i] = " ";
  }
  return masked.join("");
}

export function markdownCodeRanges(source: string): [number, number][] {
  const structure = hickLangReady() && source.includes("<") && source.includes(":") ? parseStructure(source) : undefined;
  const metadata = yamlFrontmatter(source);
  const literal: [number, number][] = structure ? verbatimRanges(structure.blocks) : [];
  if (metadata) literal.push([0, metadata.end]);
  const masked = maskMarkdownRanges(source, [
    ...literal, ...(structure?.tags.map(tag => [tag.from, tag.to] as const) ?? []),
  ]);
  markdownLanguage.parser.parse(masked).iterate({ enter(node) {
    if (node.name === "FencedCode" || node.name === "CodeBlock" || node.name === "InlineCode") {
      literal.push([node.from, node.to]);
      return false;
    }
  } });
  const merged: [number, number][] = [];
  for (const [from, to] of literal.sort((a, b) => a[0] - b[0])) {
    const previous = merged.at(-1);
    if (previous && from <= previous[1]) previous[1] = Math.max(previous[1], to);
    else if (from < to) merged.push([from, to]);
  }
  return merged;
}

export function proseFileReferences(
  source: string,
  literal: readonly (readonly [number, number])[] = [],
  markdownLinks = findLinks(source),
): MdLink[] {
  const references = findFileReferences(source);
  if (!references.length) return references;
  const structure = source.includes("<") && source.includes(":") ? parseStructure(source) : undefined;
  const hidden = structure ? [
    ...verbatimRanges(structure.blocks), ...structure.tags.map(tag => [tag.from, tag.to] as const),
  ] : [];
  const excluded = [...literal, ...hidden, ...markdownLinks.map(link => [link.from, link.to] as const)];
  // Blank Hickory tags and payloads so the Markdown parser can see the prose
  // inside a document container. Keep UTF-16 offsets in the authored buffer.
  markdownLanguage.parser.parse(maskMarkdownRanges(source, hidden)).iterate({ enter(node) {
    if (["FencedCode", "CodeBlock", "InlineCode", "HTMLBlock", "Link", "Image"].includes(node.name)) {
      excluded.push([node.from, node.to]);
      return false;
    }
  } });
  const metadata = yamlFrontmatter(source);
  if (metadata) excluded.push([0, metadata.end]);
  return references.filter(link => !excluded.some(([from, to]) => link.from < to && link.to > from));
}

</storycode:copy>
<a id="f-c2f7bc821e36-execBlocksOf"></a>
### `execBlocksOf`

Exec blocks in document order (the widget/cell list).

<storycode:copy id="f-c2f7bc821e36-execBlocksOf">
/** Exec blocks in document order (the widget/cell list). */
export function execBlocksOf(structure: HickDocStructure): HickBlock[] {
  return structure.blocks.filter((b) => b.name === "exec");
}

</storycode:copy>
<a id="f-c2f7bc821e36-ProseFence"></a>
### `ProseFence`

A fenced code block sitting in the document's PROSE.

<storycode:copy id="f-c2f7bc821e36-ProseFence">
/** A fenced code block sitting in the document's PROSE. */
export interface ProseFence {
  /** Whole fence, both fence lines included. */
  from: number;
  to: number;
  /** Whether the closing marker is present. An unfinished fence is still
   * code while someone is typing it, but cannot be converted to a cell. */
  closed: boolean;
  /** The info string after the opening fence: `python`, `bash`, or "". */
  info: string;
  /** The text between the fence lines, without the trailing newline. */
  body: string;
}

</storycode:copy>
<a id="f-c2f7bc821e36-scanProseFences"></a>
### `scanProseFences`

Fenced code blocks in the document's prose — the ones a person could mean
to run.
A fence inside a verbatim block is deliberately excluded: three backticks
in a `hick:file` body are content of a generated file, and in an exec they
are part of a command. Only prose fences are offered for conversion, and
only CLOSED ones — an unterminated fence has no end for the element to
take, and guessing where it stops would rewrite text nobody pointed at.

<storycode:copy id="f-c2f7bc821e36-scanProseFences">
/**
 * Fenced code blocks in the document's prose — the ones a person could mean
 * to run.
 *
 * A fence inside a verbatim block is deliberately excluded: three backticks
 * in a `hick:file` body are content of a generated file, and in an exec they
 * are part of a command. Only prose fences are offered for conversion, and
 * only CLOSED ones — an unterminated fence has no end for the element to
 * take, and guessing where it stops would rewrite text nobody pointed at.
 */
function scanProseFences(
  structure: HickDocStructure,
  text: string,
  includeUnclosed: boolean,
): ProseFence[] {
  const verbatim = verbatimRanges(structure.blocks);
  const fences: ProseFence[] = [];
  let openAt = -1;
  let marker = "";
  let info = "";
  let bodyFrom = 0;
  let lineFrom = 0;
  for (;;) {
    const nl = text.indexOf("\n", lineFrom);
    const lineTo = nl === -1 ? text.length : nl;
    // Match the fence content and preserve its offsets in the authored text.
    const contentTo = nl !== -1 && text[lineTo - 1] === "\r" ? lineTo - 1 : lineTo;
    const m = /^ {0,3}(`{3,}|~{3,})(.*)$/.exec(text.slice(lineFrom, contentTo));
    if (m) {
      if (openAt === -1) {
        // A fence that OPENS inside verbatim payload is not prose, and
        // neither is its closer — skipping the open skips the pair.
        if (!inRanges(lineFrom, verbatim)) {
          openAt = lineFrom;
          marker = m[1];
          info = m[2].trim();
          bodyFrom = Math.min(lineTo + 1, text.length);
        }
      } else if (m[1].startsWith(marker) && m[2].trim() === "") {
        const bodyTo = text[lineFrom - 2] === "\r" ? lineFrom - 2 : lineFrom - 1;
        fences.push({
          from: openAt,
          to: contentTo,
          closed: true,
          info,
          body: text.slice(bodyFrom, Math.max(bodyFrom, bodyTo)),
        });
        openAt = -1;
      }
    }
    if (nl === -1) break;
    lineFrom = nl + 1;
  }
  if (includeUnclosed && openAt !== -1) {
    fences.push({
      from: openAt,
      to: text.length,
      closed: false,
      info,
      body: text.slice(bodyFrom),
    });
  }
  return fences;
}

</storycode:copy>
<a id="f-c2f7bc821e36-proseFences"></a>
### `proseFences`

An explicit patch fence already constructs a project act. Exclude it from ordinary
prose-fence actions, just like file, exec and output fences, so a conversion action
cannot reinterpret its diff as a command. Ordinary diff fences remain examples.


Closed prose fences, the only ones safe to replace with an exec cell.

<storycode:copy id="f-c2f7bc821e36-proseFences">
/** Closed prose fences, the only ones safe to replace with an exec cell. */
export function proseFences(structure: HickDocStructure, text: string): ProseFence[] {
  return scanProseFences(structure, text, false).filter(fence => !structure.blocks.some(block =>
    ["exec", "file", "output", "patch"].includes(block.name) && block.from === fence.from));
}

</storycode:copy>
<a id="f-c2f7bc821e36-proseCodeFences"></a>
### `proseCodeFences`

Every prose fence for display, including an unfinished one through EOF.

<storycode:copy id="f-c2f7bc821e36-proseCodeFences">
/** Every prose fence for display, including an unfinished one through EOF. */
export function proseCodeFences(structure: HickDocStructure, text: string): ProseFence[] {
  return scanProseFences(structure, text, true);
}

</storycode:copy>
<a id="f-c2f7bc821e36-fileBlocksOf"></a>
### `fileBlocksOf`

<storycode:copy id="f-c2f7bc821e36-fileBlocksOf">
/** File blocks in document order. */
export function fileBlocksOf(structure: HickDocStructure): HickBlock[] {
  return structure.blocks.filter((b) => b.name === "file");
}

</storycode:copy>
<a id="f-c2f7bc821e36-containerNamesOf"></a>
### `containerNamesOf`

Every container name this document uses, in document order.
Not just the `hick:container` declarations: a container also comes into
existence by being named on an exec (`image=` on the first one creates it),
or as the target of a fork. A chooser built only from declarations tells a
document with an implicit container that it has none, which is both wrong
and unhelpful — the name is right there in the source.

<storycode:copy id="f-c2f7bc821e36-containerNamesOf">
/**
 * Every container name this document uses, in document order.
 *
 * Not just the `hick:container` declarations: a container also comes into
 * existence by being named on an exec (`image=` on the first one creates it),
 * or as the target of a fork. A chooser built only from declarations tells a
 * document with an implicit container that it has none, which is both wrong
 * and unhelpful — the name is right there in the source.
 */
export function containerNamesOf(structure: HickDocStructure): string[] {
  const names: string[] = [];
  const add = (name: string | undefined) => {
    if (name && !names.includes(name)) names.push(name);
  };
  for (const block of structure.blocks) {
    if (block.name === "container") add(block.attrs.name);
    else if (block.name === "exec") add(block.attrs.container);
    else if (block.name === "fork") add(block.attrs.to);
  }
  // Self-closing declarations are tags, not blocks.
  for (const tag of structure.tags) {
    if (tag.closing) continue;
    if (tag.name === "container") add(tag.attrs.name);
    else if (tag.name === "fork") add(tag.attrs.to);
  }
  return names;
}

</storycode:copy>
<a id="f-c2f7bc821e36-containerBlocksOf"></a>
### `containerBlocksOf`

Container declarations in document order (the environment cards).

<storycode:copy id="f-c2f7bc821e36-containerBlocksOf">
/** Container declarations in document order (the environment cards). */
export function containerBlocksOf(structure: HickDocStructure): HickBlock[] {
  return structure.blocks.filter((b) => b.name === "container");
}

</storycode:copy>
<a id="f-c2f7bc821e36-accessRulesOf"></a>
### `accessRulesOf`

Human-readable summary of a container's `hick:allow`/`hick:deny` children,
e.g. `["network: github.com:443", "deny network *"]`. Self-closing
containers (no children) yield an empty list.

<storycode:copy id="f-c2f7bc821e36-accessRulesOf">
/**
 * Human-readable summary of a container's `hick:allow`/`hick:deny` children,
 * e.g. `["network: github.com:443", "deny network *"]`. Self-closing
 * containers (no children) yield an empty list.
 */
export function accessRulesOf(structure: HickDocStructure, container: HickBlock): string[] {
  const rules: string[] = [];
  for (const b of structure.blocks) {
    if (b.name !== "allow" && b.name !== "deny") continue;
    if (b.from < container.contentFrom || b.to > container.contentTo) continue;
    for (const [key, value] of Object.entries(b.attrs)) {
      rules.push(b.name === "deny" ? `deny ${key} ${value}` : `${key}: ${value}`);
    }
  }
  return rules;
}

</storycode:copy>
<a id="f-c2f7bc821e36-blocksNamed"></a>
### `blocksNamed`

Blocks with a given tag name, in document order.

<storycode:copy id="f-c2f7bc821e36-blocksNamed">
/** Blocks with a given tag name, in document order. */
export function blocksNamed(structure: HickDocStructure, ...names: string[]): HickBlock[] {
  return structure.blocks.filter((b) => names.includes(b.name));
}

</storycode:copy>
<a id="f-c2f7bc821e36-fragmentBlocksOf"></a>
### `fragmentBlocksOf`

Copy/cut fragment blocks in document order.

<storycode:copy id="f-c2f7bc821e36-fragmentBlocksOf">
/** Copy/cut fragment blocks in document order. */
export function fragmentBlocksOf(structure: HickDocStructure): HickBlock[] {
  return blocksNamed(structure, "copy", "cut");
}

</storycode:copy>
<a id="f-c2f7bc821e36-PICTURE_EXTENSIONS"></a>
### `PICTURE_EXTENSIONS`

File extensions a browser draws as a picture.

<storycode:copy id="f-c2f7bc821e36-PICTURE_EXTENSIONS">
/** File extensions a browser draws as a picture. */
const PICTURE_EXTENSIONS = ["svg", "png", "jpg", "jpeg", "gif", "webp", "avif"];

</storycode:copy>
<a id="f-c2f7bc821e36-isPicturePath"></a>
### `isPicturePath`

Whether a `<hick:file path=…>` writes something a browser can draw.

<storycode:copy id="f-c2f7bc821e36-isPicturePath">
/** Whether a `<hick:file path=…>` writes something a browser can draw. */
export function isPicturePath(path: string | undefined): boolean {
  if (!path) return false;
  const ext = path.split(/[?#]/)[0].split(".").pop()?.toLowerCase() ?? "";
  return PICTURE_EXTENSIONS.includes(ext);
}

</storycode:copy>
<a id="f-c2f7bc821e36-pictureBlocksOf"></a>
### `pictureBlocksOf`

`<hick:file>` blocks that write a picture, in document order.
These are the file blocks worth showing as their result: what the document
says is forty lines of R or matplotlib, and what it MEANS is a chart. The
markdown `!…` beneath such a block already draws the picture
and clicks back to the block; this is the same door from the other side.

<storycode:copy id="f-c2f7bc821e36-pictureBlocksOf">
/**
 * `<hick:file>` blocks that write a picture, in document order.
 *
 * These are the file blocks worth showing as their result: what the document
 * says is forty lines of R or matplotlib, and what it MEANS is a chart. The
 * markdown `![…](chart.svg)` beneath such a block already draws the picture
 * and clicks back to the block; this is the same door from the other side.
 */
export function pictureBlocksOf(structure: HickDocStructure): HickBlock[] {
  return blocksNamed(structure, "file").filter((b) => isPicturePath(b.attrs.path));
}

</storycode:copy>
<a id="f-c2f7bc821e36-whenBlocksOf"></a>
### `whenBlocksOf`

`hick:when` conditional blocks in document order.

<storycode:copy id="f-c2f7bc821e36-whenBlocksOf">
/** `hick:when` conditional blocks in document order. */
export function whenBlocksOf(structure: HickDocStructure): HickBlock[] {
  return blocksNamed(structure, "when");
}

</storycode:copy>
<a id="f-c2f7bc821e36-selectorMatches"></a>
### `selectorMatches`

Does a paste selector (`#id`, `.class`, or a comma list of those) refer to
this copy/cut fragment?

<storycode:copy id="f-c2f7bc821e36-selectorMatches">
/**
 * Does a paste selector (`#id`, `.class`, or a comma list of those) refer to
 * this copy/cut fragment?
 */
export function selectorMatches(selector: string | undefined, fragment: HickBlock): boolean {
  if (!selector) return false;
  const id = fragment.attrs.id;
  const classes = (fragment.attrs.class ?? "").split(/\s+/).filter(Boolean);
  for (const part of selector.split(",").map((s) => s.trim())) {
    if (id && part === `#${id}`) return true;
    if (part.startsWith(".") && classes.includes(part.slice(1))) return true;
  }
  return false;
}

</storycode:copy>
<a id="f-c2f7bc821e36-resolvePasteTarget"></a>
### `resolvePasteTarget`

The first copy/cut fragment a paste selector refers to, or null.

<storycode:copy id="f-c2f7bc821e36-resolvePasteTarget">
/** The first copy/cut fragment a paste selector refers to, or null. */
export function resolvePasteTarget(
  structure: HickDocStructure,
  selector: string | undefined,
): HickBlock | null {
  for (const frag of fragmentBlocksOf(structure)) {
    if (selectorMatches(selector, frag)) return frag;
  }
  return null;
}

</storycode:copy>
<a id="f-c2f7bc821e36-within"></a>
### `within`

<storycode:copy id="f-c2f7bc821e36-within">
function within(inner: { from: number; to: number }, from: number, to: number): boolean {
  return inner.from >= from && inner.to <= to;
}

</storycode:copy>
<a id="f-c2f7bc821e36-codeRangesOf"></a>
### `codeRangesOf`

The code sub-ranges of a verbatim block's content: the content span minus
every nested hick tag and nested block (an `expect` body is output, a
nested `exec` inside a `file` highlights under its own rules). Ranges are
sorted and non-overlapping; empty when the block has no highlightable code.

<storycode:copy id="f-c2f7bc821e36-codeRangesOf">
/**
 * The code sub-ranges of a verbatim block's content: the content span minus
 * every nested hick tag and nested block (an `expect` body is output, a
 * nested `exec` inside a `file` highlights under its own rules). Ranges are
 * sorted and non-overlapping; empty when the block has no highlightable code.
 */
export function codeRangesOf(structure: HickDocStructure, block: HickBlock): [number, number][] {
  const { contentFrom, contentTo } = block;
  if (contentTo <= contentFrom) return [];
  const cuts: [number, number][] = [];
  for (const t of structure.tags) {
    if (within(t, contentFrom, contentTo)) cuts.push([t.from, t.to]);
  }
  for (const b of structure.blocks) {
    if (b === block) continue;
    if (within(b, contentFrom, contentTo)) cuts.push([b.from, b.to]);
  }
  cuts.sort((a, b) => a[0] - b[0]);
  const out: [number, number][] = [];
  let pos = contentFrom;
  for (const [from, to] of cuts) {
    if (from > pos) out.push([pos, from]);
    pos = Math.max(pos, to);
  }
  if (pos < contentTo) out.push([pos, contentTo]);
  return out.filter(([a, b]) => b > a);
}

</storycode:copy>
<a id="f-c2f7bc821e36-languageForBlock"></a>
### `languageForBlock`

The language a block's body should highlight as, or null for plain text:
- `file`: the `language` attribute, else the path extension;
- `exec`: shell;
- `copy`/`cut`: an explicit `lang`/`language` attribute, else inferred
from where the fragment is pasted — a `hick:paste` inside a `hick:file`
whose selector matches this fragment lends the file's language.

<storycode:copy id="f-c2f7bc821e36-languageForBlock">
/**
 * The language a block's body should highlight as, or null for plain text:
 *  - `file`: the `language` attribute, else the path extension;
 *  - `exec`: shell;
 *  - `copy`/`cut`: an explicit `lang`/`language` attribute, else inferred
 *    from where the fragment is pasted — a `hick:paste` inside a `hick:file`
 *    whose selector matches this fragment lends the file's language.
 */
export function languageForBlock(
  structure: HickDocStructure,
  block: HickBlock,
): LanguageId | null {
  switch (block.name) {
    case "file":
      return normalizeLanguage(block.attrs.language) ?? languageFromPath(block.attrs.path);
    // Container setup commands use the same shell grammar as exec scripts.
    case "container":
    case "exec":
      return "shellscript";
    // A session's executed script: `<hick:action lang="bash">`. Highlighting
    // it like any other code block is the point — the agent's actions are
    // cells, not chat transcript.
    case "action":
      return normalizeLanguage(block.attrs.lang ?? block.attrs.language) ?? "shellscript";
    case "copy":
    case "cut": {
      const declared = normalizeLanguage(block.attrs.lang ?? block.attrs.language);
      if (declared) return declared;
      for (const file of fileBlocksOf(structure)) {
        const fileLang =
          normalizeLanguage(file.attrs.language) ?? languageFromPath(file.attrs.path);
        if (!fileLang) continue;
        for (const t of structure.tags) {
          if (t.name !== "paste" || !within(t, file.contentFrom, file.contentTo)) continue;
          if (selectorMatches(t.attrs.select, block)) return fileLang;
        }
      }
      return null;
    }
    default:
      return null;
  }
}

</storycode:copy>
<a id="f-c2f7bc821e36-expectRangeOf"></a>
### `expectRangeOf`

Content range of the first `hick:expect` block nested in `exec`, or null.
Used to style the expect body in the source as the verified output.

<storycode:copy id="f-c2f7bc821e36-expectRangeOf">
/**
 * Content range of the first `hick:expect` block nested in `exec`, or null.
 * Used to style the expect body in the source as the verified output.
 */
export function expectRangeOf(
  structure: HickDocStructure,
  exec: HickBlock,
): [number, number] | null {
  for (const b of structure.blocks) {
    if (b.name !== "expect") continue;
    if (b.from < exec.contentFrom || b.to > exec.contentTo) continue;
    if (b.contentTo <= b.contentFrom) return null;
    return [b.contentFrom, b.contentTo];
  }
  return null;
}
</storycode:copy>

### Assemble `apps/web/src/editor/hickDoc.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/editor/hickDoc.ts"><storycode:paste select="#f-c2f7bc821e36-HickTag"/><storycode:paste select="#f-c2f7bc821e36-HickBlock"/><storycode:paste select="#f-c2f7bc821e36-Heading"/><storycode:paste select="#f-c2f7bc821e36-QuoteLine"/><storycode:paste select="#f-c2f7bc821e36-TaskItem"/><storycode:paste select="#f-c2f7bc821e36-InlineMark"/><storycode:paste select="#f-c2f7bc821e36-HickDocStructure"/><storycode:paste select="#f-c2f7bc821e36-byteToUnit"/><storycode:paste select="#f-c2f7bc821e36-attrNameRanges"/><storycode:paste select="#f-c2f7bc821e36-parseStructure"/><storycode:paste select="#f-c2f7bc821e36-PROSE_CONTAINERS"/><storycode:paste select="#f-c2f7bc821e36-verbatimRanges"/><storycode:paste select="#f-c2f7bc821e36-inRanges"/><storycode:paste select="#f-c2f7bc821e36-HEADING_RE"/><storycode:paste select="#f-c2f7bc821e36-QUOTE_RE"/><storycode:paste select="#f-c2f7bc821e36-TASK_RE"/><storycode:paste select="#f-c2f7bc821e36-CODE_RE"/><storycode:paste select="#f-c2f7bc821e36-STRONG_RE"/><storycode:paste select="#f-c2f7bc821e36-EM_RE"/><storycode:paste select="#f-c2f7bc821e36-scanInline"/><storycode:paste select="#yaml-frontmatter-boundary"/><storycode:paste select="#f-c2f7bc821e36-scanMarkdownProse"/><storycode:paste select="#f-c2f7bc821e36-parseHickDoc"/><storycode:paste select="#f-c2f7bc821e36-execBlocksOf"/><storycode:paste select="#f-c2f7bc821e36-ProseFence"/><storycode:paste select="#f-c2f7bc821e36-scanProseFences"/><storycode:paste select="#f-c2f7bc821e36-proseFences"/><storycode:paste select="#f-c2f7bc821e36-proseCodeFences"/><storycode:paste select="#f-c2f7bc821e36-fileBlocksOf"/><storycode:paste select="#f-c2f7bc821e36-containerNamesOf"/><storycode:paste select="#f-c2f7bc821e36-containerBlocksOf"/><storycode:paste select="#f-c2f7bc821e36-accessRulesOf"/><storycode:paste select="#f-c2f7bc821e36-blocksNamed"/><storycode:paste select="#f-c2f7bc821e36-fragmentBlocksOf"/><storycode:paste select="#f-c2f7bc821e36-PICTURE_EXTENSIONS"/><storycode:paste select="#f-c2f7bc821e36-isPicturePath"/><storycode:paste select="#f-c2f7bc821e36-pictureBlocksOf"/><storycode:paste select="#f-c2f7bc821e36-whenBlocksOf"/><storycode:paste select="#f-c2f7bc821e36-selectorMatches"/><storycode:paste select="#f-c2f7bc821e36-resolvePasteTarget"/><storycode:paste select="#f-c2f7bc821e36-within"/><storycode:paste select="#f-c2f7bc821e36-codeRangesOf"/><storycode:paste select="#f-c2f7bc821e36-languageForBlock"/><storycode:paste select="#f-c2f7bc821e36-expectRangeOf"/></storycode:file>

</storycode:doc>
