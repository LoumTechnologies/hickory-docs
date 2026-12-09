<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Markdown Quotes And Task Lists Are Read As Prose

For: Authors editing executable documents and the files those documents produce.

Given any buffer this app styles as markdown — a `.md` document's prose, a
woven `.md` output pane, a plain markdown file — when a line opens with one or
more `>` markers, then that line is drawn as a quote at its nesting depth; and
when a list item's marker is followed by `[ ]` or `[x]`, then its box is drawn
as a checkbox that a single click toggles in the source.

## Read and edit block markers in place

The simple frontends and read-only homepage render quote rules, ordered labels,
bullets and checkboxes over the Markdown source. A caret exposes the syntax of
its list line or every line in its quote block. Moving it away restores the
formatted presentation. Selecting text within a quote and copying it omits the
quote prefixes on every selected line while keeping the selected text and
line breaks. The browser and Apple apply this clipboard projection only to Copy
within a quote. Android uses the editor's visual-text clipboard behavior.

The browser groups consecutive quoted rows in the prose scan. Selection and
clipboard handling use those same source coordinates. Apple and Android use
their native Markdown snapshots and editor presentation paths. See the
[native inline editing chapter](../../../frontends/inline-editing.md).

## Continue a list while typing

In the document editor, Enter after a list marker continues the item at the
caret with the same indentation and bullet, or the next ordered number. A new
task item starts unchecked; Enter on an empty item removes its marker. Code
fences and non-prose cell payloads retain ordinary Enter behavior. Tab indents
the current line, including at column zero; Shift-Tab unindents it.

The [keyboard implementation](../../../mechanisms/apps/web/src/editor/DocumentEditor.tsx.md#f-aab82870e517-export_statement)
and mounted-editor cases
cover this addition. On 2026-11-01, all 12 focused keyboard cases passed in
Vitest/jsdom and the web TypeScript check passed. This checks source edits and
keymap dispatch; it does not claim browser layout or human acceptance.

## Cursor-aware horizontal rules

Blank-separated dash rules draw to the soft wrap marker while inactive and show
the original characters whenever a selection head enters their line. The source
stays editable with native cursor positioning. Fenced code, verbatim Hickory
payloads, indented code and Setext underlines remain literal.

On 2026-11-01, the focused markdownStyling and wysiwyg suites passed (21 tests).
The changed pages reconstructed and passed byte agreement in isolation. Whole
project generate/check/audit could not complete because the existing source
`mechanisms/crates/hickory-agent/src/bin/token_economics.rs.md` is missing.
Browser geometry and human visual acceptance remain unverified.

## Read the detailed requirements

- [Requirements 1](requirements/01.md)


Earlier wording and all later notes remain in [the preserved original](../../../support/files/docs/guarantees/authoring/markdown-quotes-and-task-lists-are-read-as-prose.md.md). The paragraph ledger records their exact ranges and dispositions.

Requirement decision: Retain the existing requirement without inferring new intent. Separate evidence history and retain follow-up paragraphs for review; no new implementation verification is claimed.

Implementation review: not verified. Executed checks and human judgment are recorded separately. Source and test changes stale earlier evidence.


## Read the retained requirement detail

- [Requirement detail](requirements/01.md)
<storycode:include file="requirements/01.md" />

## Implementation

<a id="output-59145de2de8b"></a>
## `apps/web/src/editor/markdownStyling.test.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Markdown Quotes And Task Lists Are Read As Prose](contract.md).

<a id="f-59145de2de8b-classOf"></a>
### `classOf`

<storycode:copy id="f-59145de2de8b-classOf">
import { describe, expect, it } from "vitest";
import { EditorState } from "@codemirror/state";
import type { Range } from "@codemirror/state";
import { EditorView, type Decoration } from "@codemirror/view";
import {
  fencedCodeRanges,
  isMarkdownPath,
  markdownDecorations,
  markdownTypography,
  horizontalRuleStyling,
  parseMarkdownProse,
  proseDecorationRanges,
} from "./markdownStyling";

const classOf = (r: Range<Decoration>) =>
  (r.value.spec as { class?: string }).class ?? "";

</storycode:copy>
<a id="f-59145de2de8b-expression_statement"></a>
### `expression_statement`

Frontmatter is YAML rather than prose. This witness checks a malformed flow
sequence still receives YAML colours, its comment is not drawn as a heading,
and decorations leave the source intact.

The focused editor witness mounts mixed Markdown in writable and read-only
modes. It checks the literal DOM ranges, including a quoted fence and
captured output, against the same unchanged source and selection.

<storycode:copy id="f-59145de2de8b-expression_statement">
it("colours YAML frontmatter and keeps its comments out of Markdown prose", async () => {
  const { Decoration } = await import("@codemirror/view");
  const { yamlFrontmatter, parseHickDoc } = await import("./hickDoc");
  const { fenceHighlightRanges } = await import("./markdownFences");
  const source = "\uFEFF---\r\n# metadata comment\r\ntitle: [broken\r\n...\r\n# Visible heading\n";
  const metadata = yamlFrontmatter(source)!;
  expect(source.slice(metadata.from, metadata.to)).toBe("# metadata comment\r\ntitle: [broken\r\n");
  const structure = parseHickDoc(source);
  expect(structure.headings.map(h => source.slice(h.markTo, h.to))).toEqual(["Visible heading"]);
  const state = EditorState.create({ doc: source });
  const original = state.doc.toString();
  const drawnMetadata = yamlFrontmatter(original)!;
  const ranges = fenceHighlightRanges(state, structure, [{ from: 0, to: source.length }], cls => Decoration.mark({ class: cls }));
  expect(ranges.length).toBeGreaterThan(0);
  expect(ranges.every(range => range.from >= drawnMetadata.from && range.to <= drawnMetadata.to)).toBe(true);
  expect(state.doc.toString()).toBe(original);
  expect(yamlFrontmatter("# Body\n---\na: b\n---\n")).toBeNull();
  expect(yamlFrontmatter("---\na: b\n")).toBeNull();
});


it("keeps code font ranges in both editable and read-only Markdown", async () => {
  const { vi } = await import("vitest");
  const source = [
    '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">',
    "A Unicode heading 🦀 with `inline code`.",
    "",
    "> ~~~~",
    "> fenced source",
    "> ~~~~",
    "",
    '<h:output id="result">',
    "captured stdout",
    "</h:output>",
    "",
    "More prose.",
    "</h:doc>",
  ].join("\n");
  for (const readOnly of [false, true]) {
    const view = new EditorView({ state: EditorState.create({
      doc: source, selection: { anchor: 55 },
      extensions: [EditorState.readOnly.of(readOnly), markdownTypography()],
    }) });
    try {
      expect(view.contentDOM.classList.contains("cm-markdown-typography")).toBe(true);
      await vi.waitFor(() => {
        const literals = Array.from(view.contentDOM.querySelectorAll(".cm-md-literal-font"), span => span.textContent);
        expect(literals).toEqual(expect.arrayContaining(["`inline code`", "> fenced source", "captured stdout"]));
        expect(literals.join(" ")).not.toContain("More prose.");
      });
      expect(view.state.doc.toString()).toBe(source);
      expect(view.state.selection.main.head).toBe(55);
    } finally { view.destroy(); }
  }
});

describe("markdownStyling — parseMarkdownProse", () => {
  it("finds headings with their level and dimmed `#` mark range", () => {
    const src = "# Title\n\nprose\n\n### Deep\n";
    const { headings } = parseMarkdownProse(src);
    expect(headings.map((h) => h.level)).toEqual([1, 3]);
    expect(src.slice(headings[0].markFrom, headings[0].markTo)).toBe("# ");
    expect(src.slice(headings[0].from, headings[0].to)).toBe("# Title");
  });

  it("finds strong, em, and inline code with delimiter ranges", () => {
    const src = "some **bold** and *em* and `code` here";
    const { inline } = parseMarkdownProse(src);
    expect(inline.map((m) => m.kind).sort()).toEqual(["code", "em", "strong"]);
    const strong = inline.find((m) => m.kind === "strong")!;
    expect(src.slice(strong.from, strong.to)).toBe("bold");
    expect(src.slice(strong.openFrom, strong.openTo)).toBe("**");
    expect(src.slice(strong.closeFrom, strong.closeTo)).toBe("**");
  });

  it("does not style prose inside fenced code blocks", () => {
    const src = "# Real\n```sh\n# comment, not a heading\n**not bold**\n```\n**bold**\n";
    const { headings, inline } = parseMarkdownProse(src);
    expect(headings).toHaveLength(1);
    expect(src.slice(headings[0].from, headings[0].to)).toBe("# Real");
    expect(inline).toHaveLength(1);
    expect(src.slice(inline[0].from, inline[0].to)).toBe("bold");
  });
});

</storycode:copy>
<a id="f-59145de2de8b-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-59145de2de8b-expression_statement-2">
describe("markdownStyling — fencedCodeRanges", () => {
  it("pairs matching fences, fence lines included", () => {
    const src = "a\n```\ncode\n```\nb\n";
    const ranges = fencedCodeRanges(src);
    expect(ranges).toHaveLength(1);
    expect(src.slice(ranges[0][0], ranges[0][1])).toBe("```\ncode\n```");
  });

  it("runs an unclosed fence to the end of the text", () => {
    const src = "```\nnever closed\n# not a heading";
    expect(fencedCodeRanges(src)).toEqual([[0, src.length]]);
    expect(parseMarkdownProse(src).headings).toHaveLength(0);
  });

  it("does not close ``` with ~~~", () => {
    const src = "```\n~~~\nstill code\n```\n";
    const ranges = fencedCodeRanges(src);
    expect(ranges).toHaveLength(1);
    expect(src.slice(ranges[0][0], ranges[0][1])).toBe("```\n~~~\nstill code\n```");
  });
});

</storycode:copy>
<a id="f-59145de2de8b-expression_statement-3"></a>
### `expression_statement`

<storycode:copy id="f-59145de2de8b-expression_statement-3">
describe("markdownStyling — block quotes", () => {
  it("marks each quoted LINE with its nesting depth and marker run", () => {
    const src = "> one\n> > two\nplain\n";
    const { quotes } = parseMarkdownProse(src);
    expect(quotes.map((q) => q.depth)).toEqual([1, 2]);
    expect(src.slice(quotes[0].markFrom, quotes[0].markTo)).toBe("> ");
    expect(src.slice(quotes[1].markFrom, quotes[1].markTo)).toBe("> > ");
  });

  it("styles prose inside a quote, so `> **bold**` is both", () => {
    const src = "> a **bold** word\n";
    const { quotes, inline } = parseMarkdownProse(src);
    expect(quotes).toHaveLength(1);
    const strong = inline.find((m) => m.kind === "strong")!;
    expect(src.slice(strong.from, strong.to)).toBe("bold");
  });

  it("reads a heading inside a quote as a heading, not as a hash", () => {
    const src = "> ## Quoted heading\n";
    const { headings } = parseMarkdownProse(src);
    expect(headings.map((h) => h.level)).toEqual([2]);
    expect(src.slice(headings[0].markFrom, headings[0].markTo)).toBe("## ");
  });

  it("does not quote a line inside a fenced code block", () => {
    const src = "```sh\n> not a quote\n```\n";
    expect(parseMarkdownProse(src).quotes).toEqual([]);
  });

  it("keeps list markers inside quoted code fences literal", () => {
    const src = "> ````md\n> ```\n> - [x] literal\n> ````\n> + visible";
    const { quotes, lists, tasks } = parseMarkdownProse(src);
    expect(quotes).toHaveLength(5);
    expect(lists.map(list => src.slice(list.markFrom, list.markTo))).toEqual(["+"]);
    expect(tasks).toEqual([]);
  });

  it("gives a quote line a tinted line class and conceals its prefix", () => {
    const src = "> quoted\n";
    const classes = proseDecorationRanges(parseMarkdownProse(src), src.length).map(classOf);
    expect(classes).toContain("cm-md-quote cm-md-quote-1");
    expect(proseDecorationRanges(parseMarkdownProse(src), src.length).some(r =>
      r.from === 0 && r.to === 2 && r.value.spec.widget === undefined)).toBe(true);
  });

  it("caps the tint at three levels rather than inventing a fourth grey", () => {
    const src = "> > > > deep\n";
    const classes = proseDecorationRanges(parseMarkdownProse(src), src.length).map(classOf);
    expect(classes).toContain("cm-md-quote cm-md-quote-3");
  });
});

</storycode:copy>
<a id="f-59145de2de8b-expression_statement-4"></a>
### `expression_statement`

<storycode:copy id="f-59145de2de8b-expression_statement-4">
describe("markdownStyling — proseDecorationRanges", () => {
  it("emits a heading line class per level and a dimmed mark", () => {
    const src = "## Second\n";
    const ranges = proseDecorationRanges(parseMarkdownProse(src), src.length);
    const line = ranges.find((r) => classOf(r).includes("cm-md-heading"))!;
    expect(classOf(line)).toBe("cm-md-heading cm-md-h2");
    expect(line.from).toBe(0);
    const mark = ranges.find((r) => classOf(r) === "cm-md-mark")!;
    expect([mark.from, mark.to]).toEqual([0, 3]); // "## "
  });

  it("styles inline content and dims both delimiters", () => {
    const src = "a `x` b";
    const ranges = proseDecorationRanges(parseMarkdownProse(src), src.length);
    const byClass = (cls: string) => ranges.filter((r) => classOf(r) === cls);
    const code = byClass("cm-md-code");
    expect(code).toHaveLength(1);
    expect(src.slice(code[0].from, code[0].to)).toBe("x");
    // Opening and closing backtick each dimmed.
    expect(byClass("cm-md-mark").map((r) => src.slice(r.from, r.to))).toEqual([
      "`",
      "`",
    ]);
  });

  it("clamps ranges to the document length instead of throwing", () => {
    const src = "# Title";
    const prose = parseMarkdownProse(src);
    // Simulate a stale parse over a shorter doc.
    expect(() => proseDecorationRanges(prose, 3)).not.toThrow();
  });
});

</storycode:copy>
<a id="f-59145de2de8b-expression_statement-5"></a>
### `expression_statement`

<storycode:copy id="f-59145de2de8b-expression_statement-5">
describe("markdownStyling — markdownDecorations (extension-level)", () => {
  it("compacts only isolated headings without changing source bytes", () => {
    const src = "before\n\n# Heading\n\nFirst line\ncontinues here.\n\n```md\ncode\nunchanged\n```\n";
    const state = EditorState.create({ doc: src, extensions: [EditorState.readOnly.of(true)] });
    const compact: number[] = [];
    markdownDecorations(state).between(0, src.length, (from, _to, d) => {
      if (d.spec.class === "cm-md-compact-heading") compact.push(from);
    });
    expect(compact).toEqual([src.indexOf("# Heading")]);
    expect(state.doc.toString()).toBe(src);
  });
  it("builds a sorted decoration set over a whole buffer without changing it", () => {
    const src = "# Title\n\nSome **bold** prose.\n\n```py\n# not a heading\n```\n";
    const state = EditorState.create({ doc: src });
    const deco = markdownDecorations(state);
    const classes: string[] = [];
    deco.between(0, src.length, (_from, _to, d) => {
      classes.push((d.spec as { class?: string }).class ?? "");
    });
    expect(classes).toContain("cm-md-heading cm-md-h1");
    expect(classes).toContain("cm-md-strong");
    expect(classes.join(" ")).not.toContain("cm-md-h2");
    // Display-only: the buffer text is untouched.
    expect(state.doc.toString()).toBe(src);
  });
});

</storycode:copy>
<a id="f-59145de2de8b-expression_statement-6"></a>
### `expression_statement`

<storycode:copy id="f-59145de2de8b-expression_statement-6">
describe("cursor-aware horizontal rules", () => {
  const rules = (state: EditorState) => {
    const found: number[] = [];
    for (const set of state.facet(EditorView.decorations)) {
      if (typeof set === "function") continue;
      set.between(0, state.doc.length, (from, _to, deco) => {
        if (deco.spec.class === "cm-md-rule") found.push(from);
      });
    }
    return found;
  };
  it("reveals source on entry, restores the rule on exit, and responds to edits", () => {
    const src = "text\n\n---\n\nend";
    let state = EditorState.create({ doc: src, extensions: horizontalRuleStyling() });
    expect(rules(state)).toEqual([6]);
    state = state.update({ selection: { anchor: 7 } }).state;
    expect(rules(state)).toEqual([]);
    expect(state.doc.line(3).text).toBe("---");
    state = state.update({ selection: { anchor: 0 } }).state;
    expect(rules(state)).toEqual([6]);
    state = state.update({ changes: { from: 6, to: 7, insert: "x" } }).state;
    expect(rules(state)).toEqual([]);
  });
  it("keeps YAML delimiters literal when the cursor is in prose", () => {
    const src = "---\ntitle: hello\n\n---\n\nbody";
    const state = EditorState.create({ doc: src, selection: { anchor: src.length }, extensions: horizontalRuleStyling() });
    expect(rules(state)).toEqual([]);
  });
  it("leaves fences, payloads, four-space code and heading underlines literal", () => {
    const src = "text\n---\n\n```\n---\n```\n\n    ---\n\n---\n";
    const from = src.lastIndexOf("---");
    const state = EditorState.create({ doc: src,
      extensions: horizontalRuleStyling(() => [[from, from + 3]]) });
    expect(rules(state)).toEqual([]);
  });
});

describe("markdownStyling — isMarkdownPath", () => {
  it("matches .md and .markdown (any case), nothing else", () => {
    expect(isMarkdownPath("README.md")).toBe(true);
    expect(isMarkdownPath("docs/guide.markdown")).toBe(true);
    expect(isMarkdownPath("NOTES.MD")).toBe(true);
    expect(isMarkdownPath("main.py")).toBe(false);
    expect(isMarkdownPath("md")).toBe(false);
    expect(isMarkdownPath("archive.md.gz")).toBe(false);
  });
});
</storycode:copy>

### Assemble `apps/web/src/editor/markdownStyling.test.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/editor/markdownStyling.test.ts"><storycode:paste select="#f-59145de2de8b-classOf"/><storycode:paste select="#f-59145de2de8b-expression_statement"/><storycode:paste select="#f-59145de2de8b-expression_statement-2"/><storycode:paste select="#f-59145de2de8b-expression_statement-3"/><storycode:paste select="#f-59145de2de8b-expression_statement-4"/><storycode:paste select="#f-59145de2de8b-expression_statement-5"/><storycode:paste select="#f-59145de2de8b-expression_statement-6"/></storycode:file>

<a id="output-432a956d4c21"></a>
## `apps/web/src/editor/markdownStyling.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Markdown Quotes And Task Lists Are Read As Prose](contract.md).

<a id="f-432a956d4c21-headingLineDecos"></a>
### `headingLineDecos`

Typora-style markdown DISPLAY styling, shared between the document editor
(wysiwyg.ts, over .md prose) and the output panes (OutputEditorPane, over
a generated .md file). Decorations only — line classes and marks; nothing
here ever replaces, hides, or edits text.
Two layers:
- `proseDecorationRanges` turns already-parsed headings/inline marks into
decoration ranges. wysiwyg.ts calls this with the hick structure parse.
- `markdownStyling()` is a self-contained extension for a plain markdown
buffer: it parses the whole buffer with the same heading/inline scanner
the document editor uses (`scanMarkdownProse`), treating fenced code
blocks as verbatim, and provides the decorations from a StateField so
heading heights are part of the same update (CodeMirror's layout rule).

<storycode:copy id="f-432a956d4c21-headingLineDecos">
// Markdown presentation shared by source and output panes. Decorations can
// conceal a prefix or replace its glyphs while source and selections keep
// their original offsets.
//
// Two layers:
//  - `proseDecorationRanges` turns already-parsed headings/inline marks into
//    decoration ranges. wysiwyg.ts calls this with the hick structure parse.
//  - `markdownStyling()` is a self-contained extension for a plain markdown
//    buffer: it parses the whole buffer with the same heading/inline scanner
//    the document editor uses (`scanMarkdownProse`), treating fenced code
//    blocks as verbatim, and provides the decorations from a StateField so
//    heading heights are part of the same update (CodeMirror's layout rule).

import { EditorState, StateEffect, StateField } from "@codemirror/state";
import type { Extension, Range, Transaction } from "@codemirror/state";
import { Decoration, EditorView, ViewPlugin, WidgetType } from "@codemirror/view";
import type { DecorationSet, ViewUpdate } from "@codemirror/view";
import { markdownCodeRanges, scanMarkdownProse, yamlFrontmatter } from "./hickDoc";
import { hickLangReady, loadHickLang } from "./hickLang";
import { paragraphReading } from "./paragraphReading";
import type { Heading, InlineMark, ListMarker, ProseLine, QuoteLine, TaskItem } from "./hickDoc";

// Reuse each line decoration so the editor can keep existing DOM on updates.
export const headingLineDecos = [1, 2, 3, 4, 5, 6].map((level) =>
  Decoration.line({ class: `cm-md-heading cm-md-h${level}` }),
);
</storycode:copy>
<a id="f-432a956d4c21-mdMark"></a>
### `mdMark`

<storycode:copy id="f-432a956d4c21-mdMark">
export const mdMark = Decoration.mark({ class: "cm-md-mark" });
</storycode:copy>
<a id="f-432a956d4c21-mdStrong"></a>
### `mdStrong`

<storycode:copy id="f-432a956d4c21-mdStrong">
export const mdStrong = Decoration.mark({ class: "cm-md-strong" });
</storycode:copy>
<a id="f-432a956d4c21-mdEm"></a>
### `mdEm`

<storycode:copy id="f-432a956d4c21-mdEm">
export const mdEm = Decoration.mark({ class: "cm-md-em" });
</storycode:copy>
<a id="f-432a956d4c21-mdCode"></a>
### `mdCode`

<storycode:copy id="f-432a956d4c21-mdCode">
export const mdCode = Decoration.mark({ class: "cm-md-code" });

</storycode:copy>
<a id="f-432a956d4c21-QUOTE_DEPTHS"></a>
### `QUOTE_DEPTHS`

Quote lines, by nesting depth. Deeper than three reuses the third tint:
the point of the indent is "this is quoted", and a fourth shade of the same
grey carries no information a reader could act on.

<storycode:copy id="f-432a956d4c21-QUOTE_DEPTHS">
/** Quote lines, by nesting depth. Deeper than three reuses the third tint:
 * the point of the indent is "this is quoted", and a fourth shade of the same
 * grey carries no information a reader could act on. */
export const QUOTE_DEPTHS = 3;
</storycode:copy>
<a id="f-432a956d4c21-mdQuoteLines"></a>
### `mdQuoteLines`

<storycode:copy id="f-432a956d4c21-mdQuoteLines">
export const mdQuoteLines = [1, 2, 3].map((depth) =>
  Decoration.line({ class: `cm-md-quote cm-md-quote-${depth}` }),
);
</storycode:copy>
<a id="f-432a956d4c21-mdTaskLine"></a>
### `mdTaskLine`

<storycode:copy id="f-432a956d4c21-mdTaskLine">
export const mdTaskLine = Decoration.line({ class: "cm-md-task" });
</storycode:copy>
<a id="f-432a956d4c21-mdTaskDoneLine"></a>
### `mdTaskDoneLine`

<storycode:copy id="f-432a956d4c21-mdTaskDoneLine">
export const mdTaskDoneLine = Decoration.line({
  class: "cm-md-task cm-md-task--done",
});

</storycode:copy>
<a id="f-432a956d4c21-MarkdownProse"></a>
### Reveal and copy using source coordinates

Use collapsed selections to reveal source. While a reader drags a selection,
keep the formatted lines in place. Copy walks the selected source and omits
only the recorded quote prefixes. A quoted list item uses the same block
range for its list marker and checkbox, so all its syntax is visible at once.

<storycode:copy id="f-432a956d4c21-MarkdownProse">
export function proseCarets(state: EditorState): number[] {
  return state.selection.ranges.filter(range => range.empty).map(range => range.head);
}

export function proseSourceVisible(line: ProseLine, carets: readonly number[]): boolean {
  const { from, to } = line.quote ?? line;
  return carets.some(caret => caret >= from && caret <= to);
}

class ListLabel extends WidgetType {
  constructor(private readonly label: string) { super(); }
  eq(other: ListLabel) { return this.label === other.label; }
  toDOM() {
    const marker = document.createElement("span");
    marker.textContent = this.label;
    marker.style.color = "var(--fg-muted, currentColor)";
    return marker;
  }
  ignoreEvent() { return false; }
}

export function quoteClipboard(quotes: (state: EditorState) => readonly QuoteLine[]): Extension {
  return EditorView.domEventHandlers({
    copy(event, view) {
      const selection = view.state.selection;
      if (selection.ranges.length !== 1 || selection.main.empty || !event.clipboardData) return false;
      const { from, to } = selection.main;
      const lines = quotes(view.state);
      const block = lines.find(line => from >= line.from && from <= line.to)?.quote;
      if (!block || to > block.to + 1) return false;
      let text = "", offset = from;
      for (const line of lines) {
        if (line.quote !== block || line.markTo <= from || line.markFrom >= to) continue;
        text += view.state.sliceDoc(offset, Math.max(offset, line.markFrom));
        offset = Math.min(to, line.markTo);
      }
      if (offset === from) return false;
      text += view.state.sliceDoc(offset, to);
      event.clipboardData.setData("text/plain", text);
      return true;
    },
  });
}

export interface MarkdownProse {
  headings: Heading[];
  inline: InlineMark[];
  quotes: QuoteLine[];
  lists: ListMarker[];
  tasks: TaskItem[];
}

</storycode:copy>
<a id="f-432a956d4c21-proseDecorationRanges"></a>
### `proseDecorationRanges`

Decoration ranges for parsed markdown prose: heading lines get big type
with their `#` marks kept but dimmed; inline strong/em/code get styled
content with visible-but-dimmed delimiters. Unsorted — callers that merge
these with other ranges sort once at the end.

<storycode:copy id="f-432a956d4c21-proseDecorationRanges">
/**
 * Decoration ranges for parsed markdown prose: heading lines get big type
 * with their `#` marks kept but dimmed; inline strong/em/code get styled
 * content with visible-but-dimmed delimiters. Unsorted — callers that merge
 * these with other ranges sort once at the end.
 */
export function proseDecorationRanges(
  prose: MarkdownProse,
  docLen: number,
  carets: readonly number[] = [],
): Range<Decoration>[] {
  const ranges: Range<Decoration>[] = [];
  const clamp = (n: number) => Math.max(0, Math.min(n, docLen));
  const raw = [...prose.quotes, ...prose.lists].filter(line => proseSourceVisible(line, carets))
    .sort((a, b) => a.from - b.from);
  const revealed = new Set(raw.map(line => line.from));
  let rawIndex = 0;
  for (const h of prose.headings) {
    if (revealed.has(h.from)) continue;
    ranges.push(headingLineDecos[Math.min(h.level, 6) - 1].range(clamp(h.from)));
    if (h.markTo > h.markFrom)
      ranges.push(mdMark.range(clamp(h.markFrom), clamp(h.markTo)));
  }
  for (const quote of prose.quotes) {
    if (revealed.has(quote.from)) continue;
    const depth = Math.min(Math.max(quote.depth, 1), QUOTE_DEPTHS);
    ranges.push(mdQuoteLines[depth - 1].range(clamp(quote.from)));
    if (quote.markTo > quote.markFrom)
      ranges.push(Decoration.replace({}).range(clamp(quote.markFrom), clamp(quote.markTo)));
  }
  for (const item of prose.lists) {
    if (!revealed.has(item.from) && clamp(item.markTo) > clamp(item.markFrom))
      ranges.push(Decoration.replace({ widget: item.label ? new ListLabel(item.label) : undefined })
        .range(clamp(item.markFrom), clamp(item.markTo)));
  }
  for (const task of prose.tasks) {
    if (revealed.has(task.from)) continue;
    ranges.push(
      (task.checked ? mdTaskDoneLine : mdTaskLine).range(clamp(task.from)),
    );
    ranges.push(mdMark.range(clamp(task.boxFrom), clamp(task.boxTo)));
  }
  for (const mark of prose.inline) {
    while (rawIndex < raw.length && raw[rawIndex].to < mark.openFrom) rawIndex++;
    if (rawIndex < raw.length && mark.openFrom >= raw[rawIndex].from) continue;
    const style =
      mark.kind === "strong" ? mdStrong : mark.kind === "em" ? mdEm : mdCode;
    ranges.push(mdMark.range(clamp(mark.openFrom), clamp(mark.openTo)));
    if (mark.to > mark.from)
      ranges.push(style.range(clamp(mark.from), clamp(mark.to)));
    ranges.push(mdMark.range(clamp(mark.closeFrom), clamp(mark.closeTo)));
  }
  return ranges;
}

</storycode:copy>
<a id="f-432a956d4c21-fencedCodeRanges"></a>
### `fencedCodeRanges`

Fenced-code ranges (``` / ~~~) of a markdown text, fence lines included.
Inside a fence nothing is prose: a `# comment` in fenced shell must not
become an h1. An unclosed fence runs to the end of the text.

<storycode:copy id="f-432a956d4c21-fencedCodeRanges">
/**
 * Fenced-code ranges (``` / ~~~) of a markdown text, fence lines included.
 * Inside a fence nothing is prose: a `# comment` in fenced shell must not
 * become an h1. An unclosed fence runs to the end of the text.
 */
export function fencedCodeRanges(text: string): [number, number][] {
  const ranges: [number, number][] = [];
  let openFrom = -1;
  let fence = "";
  let lineFrom = 0;
  while (lineFrom <= text.length) {
    let lineTo = text.indexOf("\n", lineFrom);
    if (lineTo < 0) lineTo = text.length;
    const m = /^ {0,3}(```|~~~)/.exec(text.slice(lineFrom, lineTo));
    if (m) {
      if (openFrom < 0) {
        openFrom = lineFrom;
        fence = m[1];
      } else if (m[1] === fence) {
        ranges.push([openFrom, lineTo]);
        openFrom = -1;
      }
    }
    lineFrom = lineTo + 1;
  }
  if (openFrom >= 0) ranges.push([openFrom, text.length]);
  return ranges;
}

</storycode:copy>
<a id="f-432a956d4c21-parseMarkdownProse"></a>
### `parseMarkdownProse`

Headings + inline marks of a plain markdown text (fences are verbatim).

<storycode:copy id="f-432a956d4c21-parseMarkdownProse">
/** Headings + inline marks of a plain markdown text (fences are verbatim). */
export function parseMarkdownProse(text: string): MarkdownProse {
  return scanMarkdownProse(text, [], []);
}

</storycode:copy>
<a id="f-432a956d4c21-markdownDecorations"></a>
### `markdownDecorations`

All markdown display decorations for a plain markdown buffer.

<storycode:copy id="f-432a956d4c21-markdownDecorations">
/** All markdown display decorations for a plain markdown buffer. */
const plainProseCache = new WeakMap<EditorState["doc"], MarkdownProse>();
export function markdownProseOf(state: EditorState): MarkdownProse {
  let prose = plainProseCache.get(state.doc);
  if (!prose) {
    prose = parseMarkdownProse(state.doc.toString());
    plainProseCache.set(state.doc, prose);
  }
  return prose;
}

export function markdownDecorations(state: EditorState, prose = markdownProseOf(state)): DecorationSet {
  const ranges = proseDecorationRanges(
    prose,
    state.doc.length,
    proseCarets(state),
  );
  for (const h of prose.headings) {
    const line = state.doc.lineAt(h.from);
    if (line.number > 1 && line.number < state.doc.lines &&
        !state.doc.line(line.number - 1).text.trim() && !state.doc.line(line.number + 1).text.trim()) {
      ranges.push(Decoration.line({ class: "cm-md-compact-heading" }).range(line.from));
    }
  }
  ranges.sort(
    (a, b) => a.from - b.from || a.value.startSide - b.value.startSide,
  );
  return Decoration.set(ranges, true);
}

</storycode:copy>
<a id="f-432a956d4c21-markdownField"></a>
### `markdownField`

<storycode:copy id="f-432a956d4c21-markdownField">
export function proseStyling(
  source: (state: EditorState) => MarkdownProse,
  refresh?: (transaction: Transaction) => boolean,
): Extension {
  const field = StateField.define<DecorationSet>({
    create: state => markdownDecorations(state, source(state)),
    update: (value, tr) => tr.docChanged || tr.selection || refresh?.(tr)
      ? markdownDecorations(tr.state, source(tr.state)) : value,
    provide: field => EditorView.decorations.from(field),
  });
  return [field, paragraphReading(), quoteClipboard(state => source(state).quotes), EditorView.baseTheme({
    ".cm-line.cm-md-quote": {
      color: "var(--fg-muted, CanvasText)", borderLeft: "3px solid var(--border, GrayText)",
      paddingLeft: "0.7em", marginLeft: "0.1em",
    },
    ".cm-line.cm-md-quote-2": { boxShadow: "inset 6px 0 0 -3px var(--border, GrayText)", paddingLeft: "1.3em" },
    ".cm-line.cm-md-quote-3": {
      boxShadow: "inset 6px 0 0 -3px var(--border, GrayText), inset 12px 0 0 -9px var(--border, GrayText)",
      paddingLeft: "1.9em",
    },
    ".cm-md-task--done": { color: "var(--fg-muted, GrayText)" },
    ".cm-md-checkbox": {
      display: "inline-block", width: "1.05em", height: "1.05em", lineHeight: "1.05em",
      textAlign: "center", verticalAlign: "-0.15em", marginRight: "0.15em",
      border: "1px solid var(--fg-muted, GrayText)", borderRadius: "3px", fontSize: "0.85em",
      cursor: "pointer", color: "var(--bg, Canvas)", userSelect: "none",
    },
    ".cm-md-checkbox--on": { background: "var(--accent, Highlight)", borderColor: "var(--accent, Highlight)" },
    '.cm-md-checkbox[aria-disabled="true"]': { cursor: "inherit" },
  })];
}

</storycode:copy>
<a id="f-432a956d4c21-markdownStyling"></a>
### `markdownStyling`

The output panes' markdown styling extension: same look as the document
editor's prose, display-only, composes with whatever else the pane loads.

Horizontal rules retain their source line and gutter row. On every selection change,
recompute which lines contain selection heads so moving onto a rule restores its
literal dashes before editing. A transparent line with an overlaid border keeps
native click and arrow-key positioning; it never replaces document bytes. The
border uses the same pixel measure as the wrap ruler. Blank-separated dash rules
are rendered; a dash underline immediately after prose remains a Setext heading.
Fences, YAML frontmatter delimiters and executable payloads are excluded by both editor integrations.

Apply the prose family to the content element so line numbers and other gutters
keep their own metrics. Overlay the monospace family on literal ranges. The
prose family is available at first paint. Parse literal ranges after mounting
the text and refresh them when the Hickory parser arrives. The stock editor
maps already displayed ranges over local changes until it can paint the next
reading, with a snapshot of the scroll position.

<storycode:copy id="f-432a956d4c21-markdownStyling">
const markdownCodeFont = Decoration.mark({ class: "cm-md-literal-font" });
const refreshTypography = StateEffect.define<DecorationSet>();
const typographyMarks = StateField.define<DecorationSet>({
  create: () => Decoration.none,
  update(marks, tr) {
    for (const effect of tr.effects) if (effect.is(refreshTypography)) return effect.value;
    return marks.map(tr.changes);
  },
  provide: field => EditorView.decorations.from(field),
});

const typographyReading = ViewPlugin.fromClass(class {
  private destroyed = false;
  private pending?: ReturnType<typeof setTimeout>;

  constructor(private view: EditorView) {
    this.request();
    if (!hickLangReady()) void loadHickLang().then(() => {
      if (!this.destroyed) this.request();
    }).catch(() => { /* The Markdown parser still resolves ordinary code ranges. */ });
  }

  update(update: ViewUpdate) {
    if (update.docChanged) this.request();
  }

  private request() {
    clearTimeout(this.pending);
    this.pending = setTimeout(() => {
      const { view } = this;
      const ranges = markdownCodeRanges(view.state.doc.toString()).map(
        ([from, to]) => markdownCodeFont.range(from, to));
      view.dispatch({ effects: [refreshTypography.of(Decoration.set(ranges, true)), view.scrollSnapshot()] });
    }, 0);
  }

  destroy() {
    this.destroyed = true;
    clearTimeout(this.pending);
  }
});

const typography = [
  typographyMarks,
  typographyReading,
  EditorView.contentAttributes.of({ class: "cm-markdown-typography" }),
  EditorView.baseTheme({
    ".cm-content.cm-markdown-typography": { fontFamily: "var(--markdown-prose-font, Georgia, ui-serif, serif)" },
    ".cm-md-literal-font, .cm-md-code": { fontFamily: 'var(--editor-font, ui-monospace, Menlo, Consolas, monospace)' },
  }),
];

export function markdownTypography(): Extension { return typography; }

/** Compose display-only Markdown styling into an existing source view. */
export function markdownStyling(): Extension {
  return [proseStyling(markdownProseOf), horizontalRuleStyling()];
}


/** Render dash rules except on lines containing a cursor. */
export function horizontalRuleStyling(
  excluded: (state: EditorState) => readonly (readonly [number, number])[] = () => [],
  refresh?: (transaction: Transaction) => boolean,
): Extension {
  const build = (state: EditorState): DecorationSet => {
    const text = state.doc.toString();
    const metadata = yamlFrontmatter(text);
    const blocked = [...fencedCodeRanges(text), ...excluded(state), ...(metadata ? [[0, metadata.end] as const] : [])];
    const active = new Set(state.selection.ranges.map((r) => state.doc.lineAt(r.head).number));
    const ranges: Range<Decoration>[] = [];
    for (let n = 1; n <= state.doc.lines; n++) {
      const line = state.doc.line(n);
      if (active.has(n) || !/^ {0,3}(?:-[ \t]*){3,}$/.test(line.text)) continue;
      if (blocked.some(([from, to]) => line.from < to && line.to > from)) continue;
      // A nonblank preceding paragraph makes --- a heading underline.
      if (n > 1 && state.doc.line(n - 1).text.trim() &&
          !/^ {0,3}(?:-[ \t]*){3,}$/.test(state.doc.line(n - 1).text)) continue;
      ranges.push(Decoration.line({ class: "cm-md-rule" }).range(line.from));
    }
    return Decoration.set(ranges);
  };
  return [
    StateField.define<DecorationSet>({
      create: build,
      update: (value, tr) => tr.docChanged || tr.selection || refresh?.(tr) ? build(tr.state) : value,
      provide: (field) => EditorView.decorations.from(field),
    }),
    EditorView.baseTheme({
      ".cm-line.cm-md-rule": { position: "relative", color: "transparent" },
      ".cm-line.cm-md-rule::after": {
        content: '\'""\'', position: "absolute", left: "0", top: "50%",
        width: "var(--prose-wrap, 100%)", borderTop: "1px solid var(--fg, currentColor)",
        opacity: "0.35", pointerEvents: "none",
      },
    }),
  ];
}
</storycode:copy>
<a id="f-432a956d4c21-isMarkdownPath"></a>
### `isMarkdownPath`

<storycode:copy id="f-432a956d4c21-isMarkdownPath">
/** Whether a file path names a markdown file. */
export function isMarkdownPath(path: string): boolean {
  return /\.(md|markdown)$/i.test(path);
}
</storycode:copy>

### Assemble `apps/web/src/editor/markdownStyling.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/editor/markdownStyling.ts"><storycode:paste select="#f-432a956d4c21-headingLineDecos"/><storycode:paste select="#f-432a956d4c21-mdMark"/><storycode:paste select="#f-432a956d4c21-mdStrong"/><storycode:paste select="#f-432a956d4c21-mdEm"/><storycode:paste select="#f-432a956d4c21-mdCode"/><storycode:paste select="#f-432a956d4c21-QUOTE_DEPTHS"/><storycode:paste select="#f-432a956d4c21-mdQuoteLines"/><storycode:paste select="#f-432a956d4c21-mdTaskLine"/><storycode:paste select="#f-432a956d4c21-mdTaskDoneLine"/><storycode:paste select="#f-432a956d4c21-MarkdownProse"/><storycode:paste select="#f-432a956d4c21-proseDecorationRanges"/><storycode:paste select="#f-432a956d4c21-fencedCodeRanges"/><storycode:paste select="#f-432a956d4c21-parseMarkdownProse"/><storycode:paste select="#f-432a956d4c21-markdownDecorations"/><storycode:paste select="#f-432a956d4c21-markdownField"/><storycode:paste select="#f-432a956d4c21-markdownStyling"/><storycode:paste select="#f-432a956d4c21-isMarkdownPath"/></storycode:file>

<a id="output-4284e1f70acf"></a>
## `apps/web/src/editor/taskList.test.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Markdown Quotes And Task Lists Are Read As Prose](contract.md).

<a id="f-4284e1f70acf-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-4284e1f70acf-expression_statement">
import { describe, expect, it } from "vitest";
import { EditorState } from "@codemirror/state";
import { EditorView } from "@codemirror/view";

import { parseMarkdownProse } from "./markdownStyling";
import { parseHickDoc } from "./hickDoc";
import { taskCheckboxes, toggleTaskAt } from "./taskList";

describe("task lists — the scan", () => {
  it("finds bullet and ordered items, checked and not", () => {
    const src = "- [ ] open\n* [x] closed\n1. [X] numbered\n";
    const { tasks } = parseMarkdownProse(src);
    expect(tasks.map((t) => t.checked)).toEqual([false, true, true]);
    expect(src.slice(tasks[0].boxFrom, tasks[0].boxTo)).toBe("[ ]");
    expect(src.slice(tasks[2].boxFrom, tasks[2].boxTo)).toBe("[X]");
  });

  it("ignores a bare bracket pair that is prose about brackets", () => {
    // Without the bullet in the match, a sentence mentioning `[ ]` would grow
    // a checkbox in the middle of a paragraph.
    expect(parseMarkdownProse("the empty box [ ] means nothing here\n").tasks).toEqual([]);
  });

  it("wants whitespace after the box, so `[x]y` is a link-ish literal", () => {
    expect(parseMarkdownProse("- [x]done\n").tasks).toEqual([]);
  });

  it("reads a task nested inside a quote", () => {
    const src = "> - [ ] quoted todo\n";
    const { tasks, quotes } = parseMarkdownProse(src);
    expect(quotes).toHaveLength(1);
    expect(tasks).toHaveLength(1);
    expect(src.slice(tasks[0].boxFrom, tasks[0].boxTo)).toBe("[ ]");
  });

  it("does not see a checkbox inside an exec cell's payload", () => {
    // The payload of a cell is a command, and `- [ ]` in it is an argument.
    const src = '<hick:exec>\n- [ ] not a checkbox\n</hick:exec>\n\n- [ ] a checkbox\n';
    const { tasks } = parseHickDoc(src);
    expect(tasks).toHaveLength(1);
    expect(src.slice(tasks[0].from, tasks[0].to)).toBe("- [ ] a checkbox");
  });
});

</storycode:copy>
<a id="f-4284e1f70acf-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-4284e1f70acf-expression_statement-2">
describe("task lists — toggling", () => {
  const src = "- [ ] one\n- [x] two\n";

  it("checks an empty box with a lowercase x", () => {
    expect(toggleTaskAt(src, 3)).toEqual({ from: 3, to: 4, insert: "x" });
  });

  it("clears a checked box, wherever on the line the click landed", () => {
    // Position 14 is inside the word "two", not on the box itself.
    expect(toggleTaskAt(src, 14)).toEqual({ from: 13, to: 14, insert: " " });
  });

  it("normalises a capital X to an empty box rather than to lowercase", () => {
    expect(toggleTaskAt("- [X] shout\n", 0)).toEqual({ from: 3, to: 4, insert: " " });
  });

  it("answers null off a task line, so a stray click edits nothing", () => {
    expect(toggleTaskAt("just prose\n", 4)).toBeNull();
  });
});

</storycode:copy>
<a id="f-4284e1f70acf-expression_statement-3"></a>
### `expression_statement`

<storycode:copy id="f-4284e1f70acf-expression_statement-3">
describe("task lists — the checkbox decoration", () => {
  const mount = (doc: string, cursor: number) => {
    const view = new EditorView({
      state: EditorState.create({
        doc,
        selection: { anchor: cursor },
        extensions: [taskCheckboxes()],
      }),
      parent: document.body,
    });
    return view;
  };

  it("replaces the box everywhere except the line holding the cursor", () => {
    // A person who put the caret on a task line is editing its text, and a
    // box they cannot see is a box they cannot fix.
    const view = mount("- [ ] one\n- [x] two\n", 2);
    const boxes = view.dom.querySelectorAll(".cm-md-checkbox");
    expect(boxes).toHaveLength(1);
    expect(boxes[0].getAttribute("aria-checked")).toBe("true");
    expect(view.state.doc.toString()).toContain("- [ ] one");
    view.destroy();
  });

  it("draws an unchecked box with no glyph and a checked one with a tick", () => {
    const view = mount("- [ ] one\n- [x] two\n", 20);
    const boxes = [...view.dom.querySelectorAll(".cm-md-checkbox")];
    expect(boxes).toHaveLength(2);
    expect(boxes[0].textContent).toBe("");
    expect(boxes[1].textContent).toBe("\u2713");
    view.destroy();
  });

  it("edits the document when a box is pressed", () => {
    const view = mount("- [ ] one\n", 10);
    const box = view.dom.querySelector(".cm-md-checkbox") as HTMLElement;
    box.dispatchEvent(new MouseEvent("mousedown", { bubbles: true }));
    expect(view.state.doc.toString()).toBe("- [x] one\n");
    view.destroy();
  });

  it("offers no checkbox in a buffer that has no tasks", () => {
    const view = mount("# just prose\n", 0);
    expect(view.dom.querySelectorAll(".cm-md-checkbox")).toHaveLength(0);
    view.destroy();
  });
});
</storycode:copy>

### Assemble `apps/web/src/editor/taskList.test.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/editor/taskList.test.ts"><storycode:paste select="#f-4284e1f70acf-expression_statement"/><storycode:paste select="#f-4284e1f70acf-expression_statement-2"/><storycode:paste select="#f-4284e1f70acf-expression_statement-3"/></storycode:file>

## Implementation review

### Implementation

- apps/web/src/components/OutputEditorPane.tsx
- [apps/web/src/components/PlainFilePane.tsx](../../../mechanisms/apps/web/src/components/PlainFilePane.tsx.md#output-2f891a49445f)
- [apps/web/src/editor/DocumentEditor.tsx](../../../mechanisms/apps/web/src/editor/DocumentEditor.tsx.md#output-aab82870e517)
- [apps/web/src/editor/hickDoc.ts](../../../mechanisms/apps/web/src/editor/hickDoc.ts.md#output-c2f7bc821e36)
- [apps/web/src/editor/markdownStyling.ts](contract.md#output-432a956d4c21)
- [apps/web/src/editor/taskList.ts](../../../mechanisms/apps/web/src/editor/taskList.ts.md#output-529a1371d56c)
- [apps/web/src/styles.css](../../../mechanisms/apps/web/src/styles.css.md#output-8695905e2358)

### Tests and fixtures

- [apps/web/src/editor/markdownStyling.test.ts](contract.md#output-59145de2de8b)
- [apps/web/src/editor/taskList.test.ts](contract.md#output-4284e1f70acf)

### Evidence status

- Implementation review: not verified. Retention does not renew an implementation review.
- Executed checks: [the run record](../../../evidence/focused-checks.md) lists actual executions.
- Human judgment: stakeholder priorities confirmed; individual requirement acceptance remains unrecorded.
- Dependencies: exact cited-file hashes are in the capture and source entries. Transitive source and environment changes can also stale evidence.

</storycode:doc>
