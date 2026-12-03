<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/editor/rendered.ts

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-4f5444d21411"></a>
## `apps/web/src/editor/rendered.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Trace conversation passages without confusing context with support](../../../../../guarantees/agent/an-answer-in-the-agent-pane-has-ribbons/contract.md), [A Diagram Names What Proves It](../../../../../guarantees/authoring/a-diagram-names-what-proves-it/contract.md), [A Generated Picture Shows As A Picture](../../../../../guarantees/authoring/a-generated-picture-shows-as-a-picture/contract.md), [A Literate File Opens Rendered, And Its Source Is One Click Away](../../../../../guarantees/authoring/a-literate-file-opens-rendered/contract.md), [A Table Is A Dataset And A Paragraph](../../../../../guarantees/authoring/a-table-is-a-dataset-and-a-paragraph/contract.md), [An Equation Renders And Shows Its Source](../../../../../guarantees/authoring/an-equation-renders-and-shows-its-source/contract.md), [Cell formatting keeps numbers numeric](../../../../../guarantees/authoring/cell-formatting-keeps-numbers-numeric/contract.md), [Markdown tables use the table editor](../../../../../guarantees/authoring/markdown-tables-use-the-table-editor/contract.md), [The Gutters Never Skip A Number](../../../../../guarantees/authoring/the-gutters-never-skip-a-number/contract.md), [An Ingested Block Is Marked In The Document View Too](../../../../../guarantees/editor-intelligence/an-ingested-block-is-marked-in-the-document-view-too/contract.md), [An Ingested Cell Names Itself In The Document View](../../../../../guarantees/editor-intelligence/an-ingested-cell-names-itself-in-the-document-view/contract.md), [An Element Is Drawn By Its View](../../../../../guarantees/language/an-element-is-drawn-by-its-view/contract.md).

<a id="f-4f5444d21411-renderBlock"></a>
### `renderBlock`

Blocks that show their RESULT instead of their source.
A literate file is meant to be read. Opening one and finding
`<hick:diagram renderer="mermaid">` above nine lines of graph syntax is
reading the machinery instead of the document — so an exec cell and a
diagram render by default, and their source is one click away.
Source-view exec cells also attach an output widget after their closing
line, so newly typed commands can stay editable while their results stream.
The rendered-view mechanism is a fold, not an overlay: a block replacement decoration
swaps the block's LINES for the rendered widget, exactly the way a
collapsed region works. That distinction is what keeps the gutters honest.
A block *widget* adds a screen row with no document line behind it, so the
numbers step over a row that exists; a block *replacement* removes the rows
it stands for, so the numbers step over lines that are genuinely not shown
— which is what folding has always meant and what every editor's fold
arrow already teaches. See
Which blocks are rendered is remembered as DOCUMENT POSITIONS, mapped
through every change. Keying on "the third exec" would move the state to
the wrong block the moment one is inserted above it; a mapped position
follows the block it was taken from, and quietly disappears with it.

<storycode:copy id="f-4f5444d21411-renderBlock">
// Blocks that show their RESULT instead of their source.
//
// A literate file is meant to be read. Opening one and finding
// `<hick:diagram renderer="mermaid">` above nine lines of graph syntax is
// reading the machinery instead of the document — so an exec cell and a
// diagram render by default, and their source is one click away.
//
// Source-view exec cells also attach an output widget after their closing
// line, so newly typed commands can stay editable while their results stream.
//
// The rendered-view mechanism is a fold, not an overlay: a block replacement decoration
// swaps the block's LINES for the rendered widget, exactly the way a
// collapsed region works. That distinction is what keeps the gutters honest.
// A block *widget* adds a screen row with no document line behind it, so the
// numbers step over a row that exists; a block *replacement* removes the rows
// it stands for, so the numbers step over lines that are genuinely not shown
// — which is what folding has always meant and what every editor's fold
// arrow already teaches. See
// docs/guarantees/authoring/the-gutters-never-skip-a-number.md.
//
// Which blocks are rendered is remembered as DOCUMENT POSITIONS, mapped
// through every change. Keying on "the third exec" would move the state to
// the wrong block the moment one is inserted above it; a mapped position
// follows the block it was taken from, and quietly disappears with it.

import { MapMode, StateEffect, StateField } from "@codemirror/state";
import type { EditorState, Extension, Range } from "@codemirror/state";
import { Decoration, EditorView, WidgetType } from "@codemirror/view";
import type { DecorationSet } from "@codemirror/view";

import { SlotRegistry, parserBecameReady, structureOf } from "./wysiwyg";
import { blocksNamed, codeRangesOf, pictureBlocksOf } from "./hickDoc";
import type { HickBlock, HickDocStructure } from "./hickDoc";
import { elementViews, renderableBlocks, slotKindOf } from "../elements";
import type { SlotKind } from "../elements";

/** Render this block (identified by the offset its source starts at). */
export const renderBlock = StateEffect.define<number>();
</storycode:copy>
<a id="f-4f5444d21411-showBlockSource"></a>
### `showBlockSource`

<storycode:copy id="f-4f5444d21411-showBlockSource">
/** Show this block's source instead. */
export const showBlockSource = StateEffect.define<number>();
</storycode:copy>
<a id="f-4f5444d21411-setRenderedBlocks"></a>
### `setRenderedBlocks`

Replace the whole set — how a freshly opened document is made readable.

<storycode:copy id="f-4f5444d21411-setRenderedBlocks">
/** Replace the whole set — how a freshly opened document is made readable. */
export const setRenderedBlocks = StateEffect.define<number[]>();

</storycode:copy>
<a id="f-4f5444d21411-renderedField"></a>
### `renderedField`

The block starts currently rendered.
Empty by default, and filled once when a document is opened (see
DocumentEditor). Deliberately NOT "everything is rendered unless excepted":
a block you are in the middle of typing must not turn into a picture under
the caret, and with this direction a new block simply is not in the set.

<storycode:copy id="f-4f5444d21411-renderedField">
/**
 * The block starts currently rendered.
 *
 * Empty by default, and filled once when a document is opened (see
 * DocumentEditor). Deliberately NOT "everything is rendered unless excepted":
 * a block you are in the middle of typing must not turn into a picture under
 * the caret, and with this direction a new block simply is not in the set.
 */
export const renderedField = StateField.define<readonly number[]>({
  create: () => [],
  update(value, tr) {
    let next = value;
    if (tr.docChanged) {
      next = next
        .map((pos) => tr.changes.mapPos(pos, 1, MapMode.TrackDel))
        .filter((pos): pos is number => pos !== null && pos >= 0);
    }
    for (const effect of tr.effects) {
      if (effect.is(setRenderedBlocks)) next = [...new Set(effect.value)];
      else if (effect.is(renderBlock))
        next = next.includes(effect.value) ? next : [...next, effect.value];
      else if (effect.is(showBlockSource)) next = next.filter((pos) => pos !== effect.value);
    }
    return next;
  },
});

</storycode:copy>
<a id="f-4f5444d21411-isRendered"></a>
### `isRendered`

Whether the block starting at `at` is showing its result.

<storycode:copy id="f-4f5444d21411-isRendered">
/** Whether the block starting at `at` is showing its result. */
export function isRendered(state: EditorState, at: number): boolean {
  return state.field(renderedField, false)?.includes(at) ?? false;
}

</storycode:copy>
<a id="f-4f5444d21411-export_statement"></a>
### `export_statement`

Every exec, diagram, math, table, and picture block of a document, in
order — the blocks that have something to render.

<storycode:copy id="f-4f5444d21411-export_statement">
/** Every exec, diagram, math, table, and picture block of a document, in
 * order — the blocks that have something to render. */
export { renderableBlocks } from "../elements";

</storycode:copy>
<a id="f-4f5444d21411-RenderedSlot"></a>
### `RenderedSlot`

Slots: the bridge to React, the same one the environment chip uses.

<storycode:copy id="f-4f5444d21411-RenderedSlot">
// ---------------------------------------------------------------------------
// Slots: the bridge to React, the same one the environment chip uses.
// ---------------------------------------------------------------------------

export interface RenderedSlot {
  key: string;
  el: HTMLElement;
  index: number;
  kind: SlotKind;
  /** The block's start offset — what a toggle effect carries. */
  at: number;
  /** The block's whole source span, for matching the server's exec blocks. */
  span: [number, number];
  /** exec: the commands, with nested expect output removed. diagram: source. */
  text: string;
  expectedOutput?: string;
  sourceElement?: string;
  /** diagram only. */
  renderer: string;
  /** table only: the tag's own attributes, for the grid. */
  table?: { formats?: string; format?: string; path?: string; delimiter?: string; header: boolean; language?: string };
  /** picture only: the file this block writes, as the document spells it. */
  picture?: { path: string };
  dataset?: { src: string; format: string };
  recordedOutput?: string;
  /** Source remains editable; this slot draws only the result below it. */
  outputOnly?: boolean;
  asserts: string[];
}

</storycode:copy>
<a id="f-4f5444d21411-RenderedRegistry"></a>
### `RenderedRegistry`

<storycode:copy id="f-4f5444d21411-RenderedRegistry">
export class RenderedRegistry extends SlotRegistry<RenderedSlot> {
  /**
   * Bring a registered slot up to date with the block it stands for.
   *
   * A rendered widget is kept for as long as its block exists — its `eq` is
   * the key alone — so the grid or panel inside it is never torn down by an
   * edit: not by typing a line above it (which only moves it), and not by its
   * own commit (which changes its text). Tearing it down cost two things this
   * used to get wrong. A table commit looked its block up by the offset the
   * slot was registered with, found nothing after any edit above, and
   * silently dropped the cell. And when a commit DID land, the rebuilt widget
   * remounted the grid, which forgot the selection and sent the focus back to
   * the top of the document — where Enter and Tab were supposed to step to
   * the next cell. So the slot is the stable thing: its position follows the
   * block silently (a keystroke above a table must not re-render the table),
   * and its content is replaced in place and announced, so the React side
   * re-renders the SAME mounted panel with the new source.
   */
  sync(key: string, next: Omit<RenderedSlot, "el">): void {
    const slot = this.list().find((candidate) => candidate.key === key);
    if (!slot) return;
    slot.at = next.at;
    slot.span = next.span;
    if (sameContent(slot, next)) return;
    slot.index = next.index;
    slot.kind = next.kind;
    slot.text = next.text;
    slot.renderer = next.renderer;
    slot.table = next.table;
    slot.dataset = next.dataset;
    slot.recordedOutput = next.recordedOutput;
    slot.outputOnly = next.outputOnly;
    slot.picture = next.picture;
    slot.asserts = next.asserts;
    queueMicrotask(() => this.notify());
  }
}

</storycode:copy>
<a id="f-4f5444d21411-sameContent"></a>
### `sameContent`

Whether two slot descriptions would render the same thing.

<storycode:copy id="f-4f5444d21411-sameContent">
/** Whether two slot descriptions would render the same thing. */
function sameContent(a: Omit<RenderedSlot, "el">, b: Omit<RenderedSlot, "el">): boolean {
  return (
    a.outputOnly === b.outputOnly &&
    a.index === b.index &&
    a.kind === b.kind &&
    a.text === b.text &&
    a.renderer === b.renderer &&
    a.recordedOutput === b.recordedOutput &&
    a.dataset?.src === b.dataset?.src &&
    a.dataset?.format === b.dataset?.format &&
    a.table?.format === b.table?.format &&
    a.table?.formats === b.table?.formats &&
    a.table?.path === b.table?.path &&
    a.table?.delimiter === b.table?.delimiter &&
    a.table?.header === b.table?.header &&
    a.table?.language === b.table?.language &&
    a.picture?.path === b.picture?.path &&
    a.asserts.join(" ") === b.asserts.join(" ")
  );
}

</storycode:copy>
<a id="f-4f5444d21411-RenderedWidget"></a>
### `RenderedWidget`

<storycode:copy id="f-4f5444d21411-RenderedWidget">
class RenderedWidget extends WidgetType {
  constructor(
    private registry: RenderedRegistry,
    private slot: Omit<RenderedSlot, "el">,
  ) {
    super();
  }

  eq(other: RenderedWidget) {
    // The same block is the same widget, whatever it now says: its content
    // reaches the mounted panel through the registry (see
    // RenderedRegistry.sync), never by rebuilding the DOM it lives in —
    // which would remount the panel and lose its selection and focus.
    return this.slot.key === other.slot.key && this.slot.kind === other.slot.kind;
  }

  // Two elements, and the outer one exists only to hold the gap.
  //
  // The space between a card and the text around it must be PADDING on
  // something CodeMirror measures, never MARGIN on the widget itself.
  // `measureVisibleLineHeights` takes a block widget's height from
  // `getBoundingClientRect()`, which excludes margins — so a margin here is
  // height the height map never learns about, and EVERY line below the widget
  // is off by that much. Measured in the running app on a document with one
  // exec card: 0.35rem top + bottom = 11.2px, which put each line number 11.2px
  // above the line it names, and broke Home/End inside the block below it
  // (`moveToLineBoundary` asks `posAtCoords` about a real y, and the height map
  // answered with the next line down). The card keeps `.cm-rendered` — border,
  // radius, background, and every selector already written against it.
  toDOM() {
    const frame = document.createElement("div");
    frame.className = `cm-rendered-frame${this.slot.outputOnly ? " cm-exec-output-frame" : ""}`;
    const el = document.createElement("div");
    el.className = `cm-rendered cm-rendered-${this.slot.kind}${this.slot.outputOnly ? "-output" : ""}`;
    frame.appendChild(el);
    this.registry.register({ ...this.slot, el });
    return frame;
  }

  destroy(frame: HTMLElement) {
    const el = frame.querySelector<HTMLElement>(".cm-rendered");
    this.registry.unregister(this.slot.key, el ?? frame);
  }

  get estimatedHeight() {
    // A graph scene mounts a canvas with its own minimum height; guessing the
    // mermaid number for it would put the scrollbar off by half a widget.
    if (this.slot.kind === "diagram")
      return this.slot.renderer === "graph" ? 340 : 180;
    // An equation is one or two lines of tall type, not a picture: guessing a
    // diagram's height for it makes the scrollbar lie by a screenful in a
    // document full of maths.
    if (this.slot.kind === "math") return 56;
    // A chart is drawn to its own aspect ratio inside a capped box; this is
    // the cap, so the scrollbar is right for everything but a very wide one.
    if (this.slot.kind === "picture") return 260;
    // The grid and column headings determine its height. Focus controls
    // float outside the measured rows.
    return this.slot.kind === "table" ? 190 : 90;
  }

  ignoreEvent() {
    // Interactive React UI: the editor must not read a click in here as a
    // click into text that is not being shown.
    return true;
  }
}

</storycode:copy>
<a id="f-4f5444d21411-commandOf"></a>
### `commandOf`

The command text of an exec cell: its content minus any nested expect.

<storycode:copy id="f-4f5444d21411-commandOf">
/** The command text of an exec cell: its content minus any nested expect. */
function commandOf(state: EditorState, structure: HickDocStructure, block: HickBlock): string {
  const ranges = codeRangesOf(structure, block);
  const text = ranges.length
    ? ranges.map(([from, to]) => state.doc.sliceString(from, to)).join("")
    : state.doc.sliceString(block.contentFrom, block.contentTo);
  return text.trim();
}

</storycode:copy>
<a id="f-4f5444d21411-buildRendered"></a>
### `buildRendered`

<storycode:copy id="f-4f5444d21411-buildRendered">
function buildRendered(state: EditorState, registry: RenderedRegistry): DecorationSet {
  const rendered = state.field(renderedField, false);
  if (!rendered) return Decoration.none;
  const structure = structureOf(state);
  const doc = state.doc;
  const ranges: Range<Decoration>[] = [];
  const counts = Object.fromEntries(Object.keys(elementViews).map((k) => [k, 0])) as Record<
    SlotKind,
    number
  >;
  // A picture block has TWO states and there is no third: the picture, or the
  // code that draws it — editable, as text, the way you would fix it.
  //
  // So a cell nested inside a picture block never renders on its own. Letting
  // it would put a read-only rendering of its own command between those two,
  // and a display of source you cannot type in is a state nobody asked for:
  // it looks like the editor and refuses to behave like one. It also cannot
  // coexist with the picture, since two block replacements over the same rows
  // is something CodeMirror refuses outright.
  const pictureSpans = pictureBlocksOf(structure).map((b): [number, number] => [b.from, b.to]);
  const insidePicture = (block: HickBlock) =>
    pictureSpans.some(([from, to]) => block.from > from && block.from < to);

  // A block inside a block already drawn is that block's to draw: an
  // assistant's reasoning and tool calls are part of its card, and two
  // replacements over the same rows is something CodeMirror refuses.
  let drawnTo = -1;
  for (const block of renderableBlocks(structure, doc.toString())) {
    // Which view draws it is the registry's answer, never a guess here.
    const kind = slotKindOf(block);
    if (kind === null) continue;
    const index = counts[kind]++;
    const outputOnly = kind === "exec" && !rendered.includes(block.from);
    if (!outputOnly && !rendered.includes(block.from)) continue;
    if (insidePicture(block)) continue;
    if (block.from < drawnTo) continue;
    // A cell that OWNS ingested files stops rendering where they begin.
    //
    // `hick ingest` puts a scaffolder's output inside the cell that produced
    // it, as ordinary editable `hick:file` bytes — that is the whole point of
    // the element ("editable like anything else"). A replacement over the
    // cell's full span swallows them, so a document whose subject is forty
    // scaffolded files showed a command and a transcript and no files at all.
    // The cell keeps its rendering; the bytes it owns stay text.
    const ingested = blocksNamed(structure, "ingested").find(
      (child) => child.from > block.from && child.to <= block.to,
    );
    // A saved adjacent result belongs to its cell's card. Folding the pair
    // avoids showing the same table twice and keeps a reopened notebook useful
    // before this machine has any execution transcript.
    const savedOutput = kind === "exec" && block.attrs.id ? structure.blocks.find(candidate =>
      candidate.name === "output" && candidate.attrs["output-for"] === `#${block.attrs.id}`
      && candidate.from >= block.to && !doc.sliceString(block.to, candidate.from).trim()) : undefined;
    const end = ingested ? ingested.from - 1 : savedOutput?.to ?? block.to;
    // A block replacement must cover whole lines, or CodeMirror cannot take
    // the rows out of the height map.
    const first = doc.lineAt(Math.min(block.from, doc.length));
    const last = doc.lineAt(Math.min(Math.max(end - 1, block.from), doc.length));
    if (last.to <= first.from) continue;
    const slot: Omit<RenderedSlot, "el"> = {
      key: `${kind}-${index}${outputOnly ? "-output" : ""}`,
      outputOnly,
      index,
      kind,
      at: block.from,
      span: [block.from, block.to],
      text:
        kind === "exec"
          ? commandOf(state, structure, block)
          : doc.sliceString(block.contentFrom, block.contentTo),
      sourceElement: block.name,
      expectedOutput: kind === "exec" ? (() => {
        const expected = structure.blocks.find(child => child.name === "expect" && child.from > block.from && child.to <= block.to);
        return expected ? doc.sliceString(expected.contentFrom, expected.contentTo).replace(/^\r?\n/, "") : undefined;
      })() : undefined,
      renderer: block.attrs.renderer ?? "mermaid",
      recordedOutput: savedOutput ? doc.sliceString(savedOutput.contentFrom, savedOutput.contentTo) : undefined,
      dataset: kind === "dataset" ? { src: block.attrs.src ?? "", format: block.attrs.format ?? "parquet" } : undefined,
      picture:
        kind === "picture" ? { path: block.attrs.path ?? "" } : undefined,
      table:
        kind === "table"
          ? {
              format: block.attrs.format,
              formats: block.attrs.formats,
              path: block.attrs.path,
              delimiter: block.attrs.delimiter === "tab" ? "\t" : block.attrs.delimiter,
              // A CSV with a header row is the overwhelmingly common
              // case; a document that has to say so every time is a
              // document full of noise.
              header: block.attrs.header !== "false",
              // No language means `=` is ordinary text.
              language: block.attrs.language,
            }
          : undefined,
      asserts: (block.attrs.asserts ?? "")
        .split(/\s+/)
        .filter(Boolean)
        .map((selector) => selector.replace(/^#/, "")),
    };
    // The widget below is judged equal to the one already on screen and is
    // never mounted; the slot that one registered is what must follow the
    // block — in position and in content.
    registry.sync(slot.key, slot);
    if (outputOnly) {
      ranges.push(Decoration.widget({ widget: new RenderedWidget(registry, slot), block: true, side: 1 }).range(doc.lineAt(block.to).to));
      continue;
    }
    ranges.push(
      Decoration.replace({ widget: new RenderedWidget(registry, slot), block: true }).range(
        first.from,
        last.to,
      ),
    );
    drawnTo = Math.max(drawnTo, end);
  }
  ranges.sort((a, b) => a.from - b.from);
  return Decoration.set(ranges, true);
}

</storycode:copy>
<a id="f-4f5444d21411-renderedBlocks"></a>
### `renderedBlocks`

The rendered-block extension.
A StateField rather than a ViewPlugin, and not negotiable: these
decorations change vertical layout, and CodeMirror only recomputes its
height map in the same update for field-provided decorations.

<storycode:copy id="f-4f5444d21411-renderedBlocks">
/**
 * The rendered-block extension.
 *
 * A StateField rather than a ViewPlugin, and not negotiable: these
 * decorations change vertical layout, and CodeMirror only recomputes its
 * height map in the same update for field-provided decorations.
 */
export function renderedBlocks(registry: RenderedRegistry): Extension {
  return [
    renderedField,
    // The frame lives outside Simple Browser's shadow-based widget portal.
    // Clear its clipping here and let the replacement cover the source
    // number rail (z-index 200). A focused table also clears adjacent grids.
    EditorView.baseTheme({
      ".cm-rendered-frame:has(> .cm-rendered-table)": {
        position: "relative", zIndex: 201, paddingBlock: 0,
      },
      ".cm-rendered-frame:focus-within:has(> .cm-rendered-table)": { zIndex: 202 },
      ".cm-rendered.cm-rendered-table": {
        border: 0, borderRadius: 0, overflow: "visible", background: "transparent",
      },
    }),
    // A key pressed inside a rendered widget belongs to the widget: the
    // canvas's Delete removes a node, the grid's Backspace edits a cell.
    // CodeMirror already skips keys TARGETED inside an ignoreEvent widget,
    // but that protection is an implementation detail of the widget
    // plumbing — this states the rule where the widgets are defined, so a
    // plumbing change cannot quietly hand a diagram's Delete to the buffer.
    // Returning true only tells CodeMirror the key is handled; propagation
    // continues, so the widget's own handlers still receive it. The other
    // half of the defence belongs to the widgets: an interactive panel must
    // TAKE the focus when clicked (see GraphEditorPanel), because keys
    // pressed while the buffer still holds focus target the buffer's caret,
    // and no target check can tell them apart from typing.
    EditorView.domEventHandlers({
      keydown: (event) =>
        event.target instanceof Element && event.target.closest(".cm-rendered") !== null,
    }),
    StateField.define<DecorationSet>({
      create: (state) => buildRendered(state, registry),
      update(value, tr) {
        const toggled = tr.effects.some(
          (e) => e.is(renderBlock) || e.is(showBlockSource) || e.is(setRenderedBlocks) || e.is(parserBecameReady),
        );
        return tr.docChanged || toggled ? buildRendered(tr.state, registry) : value;
      },
      provide: (f) => EditorView.decorations.from(f),
    }),
  ];
}
</storycode:copy>

### Assemble `apps/web/src/editor/rendered.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/editor/rendered.ts"><storycode:paste select="#f-4f5444d21411-renderBlock"/><storycode:paste select="#f-4f5444d21411-showBlockSource"/><storycode:paste select="#f-4f5444d21411-setRenderedBlocks"/><storycode:paste select="#f-4f5444d21411-renderedField"/><storycode:paste select="#f-4f5444d21411-isRendered"/><storycode:paste select="#f-4f5444d21411-export_statement"/><storycode:paste select="#f-4f5444d21411-RenderedSlot"/><storycode:paste select="#f-4f5444d21411-RenderedRegistry"/><storycode:paste select="#f-4f5444d21411-sameContent"/><storycode:paste select="#f-4f5444d21411-RenderedWidget"/><storycode:paste select="#f-4f5444d21411-commandOf"/><storycode:paste select="#f-4f5444d21411-buildRendered"/><storycode:paste select="#f-4f5444d21411-renderedBlocks"/></storycode:file>


## Exercise this mechanism

The test module below imports this implementation directly. Keep the assertions with the mechanism they exercise; passing reconstruction alone does not show those assertions ran.

<a id="output-1e1e27143ad4"></a>
## `apps/web/src/editor/rendered.test.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [A Generated Picture Shows As A Picture](../../../../../guarantees/authoring/a-generated-picture-shows-as-a-picture/contract.md), [A Table Is A Dataset And A Paragraph](../../../../../guarantees/authoring/a-table-is-a-dataset-and-a-paragraph/contract.md), [An Ingested Block Is Marked In The Document View Too](../../../../../guarantees/editor-intelligence/an-ingested-block-is-marked-in-the-document-view-too/contract.md).

<a id="f-1e1e27143ad4-TABLE"></a>
### `TABLE`

— a grid's edits land in the document, which requires the rendered block's
slot to know where its block is NOW, not where it was when it was drawn.

<storycode:copy id="f-1e1e27143ad4-TABLE">
// Guarantee: docs/guarantees/authoring/a-table-is-a-dataset-and-a-paragraph.md
// — a grid's edits land in the document, which requires the rendered block's
// slot to know where its block is NOW, not where it was when it was drawn.
import { describe, expect, it } from "vitest";
import { EditorState } from "@codemirror/state";
import { EditorView } from "@codemirror/view";
import { RenderedRegistry, renderedBlocks, setRenderedBlocks } from "./rendered";
import { EnvRegistry, wysiwyg } from "./wysiwyg";
import { renderedMath } from "./mathRender";
import { codeFolding, foldEffect, unfoldEffect } from "@codemirror/language";

const TABLE = '<hick:table delimiter="," header="true">\nregion,units\nnorth,120\n</hick:table>\n';

</storycode:copy>
<a id="f-1e1e27143ad4-open"></a>
### `open`

<storycode:copy id="f-1e1e27143ad4-open">
function open(doc: string) {
  const registry = new RenderedRegistry();
  const view = new EditorView({
    state: EditorState.create({ doc, extensions: [renderedBlocks(registry)] }),
    parent: document.body,
  });
  return { registry, view };
}

</storycode:copy>
<a id="f-1e1e27143ad4-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-1e1e27143ad4-expression_statement">
describe("a rendered block's slot", () => {
  it("hides a rendered table when its enclosing heading is folded", () => {
    const source = `# Section\n\n${TABLE}\n# Next\n`;
    const registry = new RenderedRegistry();
    const view = new EditorView({
      state: EditorState.create({ doc: source, extensions: [codeFolding(), renderedBlocks(registry)] }),
      parent: document.body,
    });
    try {
      view.dispatch({ effects: setRenderedBlocks.of([source.indexOf(TABLE)]) });
      expect(view.dom.querySelector(".cm-rendered-table")).not.toBeNull();
      const range = { from: "# Section".length, to: source.indexOf("# Next") - 1 };
      view.dispatch({ effects: foldEffect.of(range) });
      expect(view.dom.querySelector(".cm-rendered-table")).toBeNull();
      expect(view.state.doc.toString()).toBe(source);
      view.dispatch({ effects: unfoldEffect.of(range) });
      expect(view.dom.querySelector(".cm-rendered-table")).not.toBeNull();
    } finally {
      view.destroy();
    }
  });

  it("moves rendered tables, diagrams and math without replacing their DOM", () => {
    const diagram = "<hick:diagram>\ngraph TD; A-->B\n</hick:diagram>";
    const source = `Intro.\n\n${TABLE}\n${diagram}\n\n$x^2$\n`;
    const registry = new RenderedRegistry();
    const view = new EditorView({
      state: EditorState.create({ doc: source, extensions: [
        wysiwyg(new EnvRegistry()), renderedBlocks(registry), renderedMath(),
      ] }),
      parent: document.body,
    });
    try {
      view.dispatch({ effects: setRenderedBlocks.of([source.indexOf(TABLE), source.indexOf(diagram)]) });
      const selector = ".cm-rendered-table, .cm-rendered-diagram, .cm-math";
      const mounted = Array.from(view.dom.querySelectorAll(selector));
      expect(mounted).toHaveLength(3);
      const assertMounted = () => {
        const visible = Array.from(view.dom.querySelectorAll(selector));
        expect(visible).toHaveLength(mounted.length);
        visible.forEach((node, index) => expect(node).toBe(mounted[index]));
      };
      view.dispatch({ changes: { from: 0, insert: "😀\n" } });
      assertMounted();
      view.dispatch({ changes: { from: 0, to: "😀\n".length } });
      assertMounted();
    } finally {
      view.destroy();
    }
  });

  it("follows its block when text is inserted above it", async () => {
    const { registry, view } = open(`Intro.\n\n${TABLE}`);
    const at = view.state.doc.toString().indexOf("<hick:table");
    view.dispatch({ effects: setRenderedBlocks.of([at]) });
    await new Promise((r) => queueMicrotask(() => r(null)));
    expect(registry.list()).toHaveLength(1);
    const slot = registry.list()[0];
    expect(slot.at).toBe(at);

    // A heading typed above: the widget is unchanged (same content, same
    // key), so it is never re-mounted — and the slot must move anyway.
    const inserted = "# A heading\n";
    view.dispatch({ changes: { from: 0, insert: inserted } });
    expect(registry.list()).toHaveLength(1);
    expect(registry.list()[0]).toBe(slot); // the same object the UI holds
    expect(slot.at).toBe(at + inserted.length);
    expect(slot.span).toEqual([at + inserted.length, view.state.doc.toString().indexOf("</hick:table>") + "</hick:table>".length]);
    view.destroy();
  });

  it("keeps the same slot, with new text, when its own content changes", async () => {
    const { registry, view } = open(TABLE);
    view.dispatch({ effects: setRenderedBlocks.of([0]) });
    await new Promise((r) => queueMicrotask(() => r(null)));
    const slot = registry.list()[0];
    const el = slot.el;
    let notified = 0;
    registry.subscribe(() => notified++);
    // What a grid commit does: rewrite the body between the tags.
    const from = view.state.doc.toString().indexOf("north,120");
    view.dispatch({ changes: { from, to: from + "north,120".length, insert: "north,121" } });
    await new Promise((r) => queueMicrotask(() => r(null)));
    // Same object, same element — the panel inside it was never remounted,
    // so its selection and focus survive — and the new text is announced.
    expect(registry.list()).toHaveLength(1);
    expect(registry.list()[0]).toBe(slot);
    expect(slot.el).toBe(el);
    expect(slot.text).toContain("north,121");
    expect(notified).toBe(1);
    view.destroy();
  });

  it("does not move when the edit is below it", async () => {
    const { registry, view } = open(`${TABLE}\nAfter.`);
    view.dispatch({ effects: setRenderedBlocks.of([0]) });
    await new Promise((r) => queueMicrotask(() => r(null)));
    const slot = registry.list()[0];
    view.dispatch({ changes: { from: view.state.doc.length, insert: " More." } });
    expect(slot.at).toBe(0);
    view.destroy();
  });
});

</storycode:copy>
<a id="f-1e1e27143ad4-PICTURE"></a>
### `PICTURE`

A generated picture is shown in place of the code that draws it, and the
cell nested inside that block must not try to render at the same time.

<storycode:copy id="f-1e1e27143ad4-PICTURE">
// A generated picture is shown in place of the code that draws it, and the
// cell nested inside that block must not try to render at the same time.
const PICTURE =
  '<hick:file path="chart.svg">\n<hick:exec container="r">\nplot(x)\n</hick:exec>\n</hick:file>\n';

</storycode:copy>
<a id="f-1e1e27143ad4-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-1e1e27143ad4-expression_statement-2">
describe("a picture block", () => {
  it("renders as one slot, swallowing the cell that draws it", async () => {
    const { registry, view } = open(`Intro.\n\n${PICTURE}`);
    const doc = view.state.doc.toString();
    const file = doc.indexOf("<hick:file");
    const exec = doc.indexOf("<hick:exec");
    // Both are renderable and both are asked for — which is what a
    // freshly-opened document does. Two replacements over the same rows is
    // something CodeMirror refuses outright, so the outer block must win.
    view.dispatch({ effects: setRenderedBlocks.of([file, exec]) });
    await new Promise((r) => queueMicrotask(() => r(null)));
    const slots = registry.list();
    expect(slots).toHaveLength(1);
    expect(slots[0].kind).toBe("picture");
    expect(slots[0].picture?.path).toBe("chart.svg");
    view.destroy();
  });

  it("shows editable source — not a read-only cell — when the picture is off", async () => {
    // The two states are the picture and the code that draws it. A rendered
    // cell in between would be a display of source you cannot type in.
    const { registry, view } = open(PICTURE);
    const doc = view.state.doc.toString();
    const exec = doc.indexOf("<hick:exec");
    view.dispatch({ effects: setRenderedBlocks.of([exec]) });
    await new Promise((r) => queueMicrotask(() => r(null)));
    expect(registry.list()).toHaveLength(0);
    view.destroy();
  });

  it("still renders a cell that is not inside a picture", async () => {
    const { registry, view } = open('<hick:exec container="a">\nls\n</hick:exec>\n');
    view.dispatch({ effects: setRenderedBlocks.of([0]) });
    await new Promise((r) => queueMicrotask(() => r(null)));
    expect(registry.list().map((s) => s.kind)).toEqual(["exec"]);
    view.destroy();
  });
});

</storycode:copy>
<a id="f-1e1e27143ad4-INGESTING"></a>
### `INGESTING`

A cell that owns ingested files must not hide them.
Found by dogfooding: scaffolding.md's whole subject is the `Program.cs`
that `dotnet new` wrote, sitting inside the cell as ordinary editable
bytes — and the app showed a command, a transcript, and no files at all.

<storycode:copy id="f-1e1e27143ad4-INGESTING">
// A cell that owns ingested files must not hide them.
//
// Found by dogfooding: scaffolding.md's whole subject is the `Program.cs`
// that `dotnet new` wrote, sitting inside the cell as ordinary editable
// bytes — and the app showed a command, a transcript, and no files at all.
const INGESTING = [
  '<hick:exec container="sdk">',
  "<hick:copy id=\"scaffold\">",
  "dotnet new console -o out",
  "</hick:copy>",
  '<hick:ingested from="#scaffold" sha256="abc" at="2026-08-26" files="1" skipped="0">',
  '<hick:file path="app/Program.cs">',
  'Console.WriteLine("Hello");',
  "</hick:file>",
  "</hick:ingested>",
  "</hick:exec>",
  "",
].join("\n");

</storycode:copy>
<a id="f-1e1e27143ad4-expression_statement-3"></a>
### `expression_statement`

<storycode:copy id="f-1e1e27143ad4-expression_statement-3">
describe("a cell that owns ingested files", () => {
  it("stops rendering where the ingested bytes begin", async () => {
    const { registry, view } = open(INGESTING);
    view.dispatch({ effects: setRenderedBlocks.of([0]) });
    await new Promise((r) => queueMicrotask(() => r(null)));
    expect(registry.list().map((s) => s.kind)).toEqual(["exec"]);

    // What is on SCREEN is the test: a replacement removes the rows it
    // stands for, so the command is gone (the panel shows it) and the file
    // the cell owns is still there, as text.
    const shown = view.dom.textContent ?? "";
    expect(shown, "the command is inside the rendered panel").not.toContain(
      "dotnet new console",
    );
    expect(shown, "the ingested file must stay visible").toContain("Program.cs");
    expect(shown).toContain('Console.WriteLine("Hello");');
    view.destroy();
  });

  it("still renders the whole cell when it owns nothing", async () => {
    const { registry, view } = open('<hick:exec container="a">\nls\n</hick:exec>\n');
    view.dispatch({ effects: setRenderedBlocks.of([0]) });
    await new Promise((r) => queueMicrotask(() => r(null)));
    expect(registry.list()).toHaveLength(1);
    expect(view.dom.textContent ?? "").not.toContain("ls");
    view.destroy();
  });
});

</storycode:copy>
<a id="f-1e1e27143ad4-expression_statement-4"></a>
### `expression_statement`

<storycode:copy id="f-1e1e27143ad4-expression_statement-4">
describe("a cell's saved notebook result", () => {
  it("folds an adjacent saved result into one card while keeping the exec span for actions", async () => {
    const cell = '```python exec="true" id="summary"\ndisplay(result)\n```\n';
    const output = '```output-for="#summary" hash="snapshot"\nsaved output\n```\n';
    const { registry, view } = open(`${cell}\n${output}`);
    view.dispatch({ effects: setRenderedBlocks.of([0, cell.length + 1]) });
    await new Promise((r) => queueMicrotask(() => r(null)));
    expect(registry.list()).toHaveLength(1);
    expect(registry.list()[0].kind).toBe("exec");
    expect(registry.list()[0].recordedOutput).toContain("saved output");
    expect(registry.list()[0].text).toContain("display(result)");
    expect(view.dom.textContent).not.toContain("saved output");
    view.destroy();
  });
});
</storycode:copy>

### Assemble `apps/web/src/editor/rendered.test.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/editor/rendered.test.ts"><storycode:paste select="#f-1e1e27143ad4-TABLE"/><storycode:paste select="#f-1e1e27143ad4-open"/><storycode:paste select="#f-1e1e27143ad4-expression_statement"/><storycode:paste select="#f-1e1e27143ad4-PICTURE"/><storycode:paste select="#f-1e1e27143ad4-expression_statement-2"/><storycode:paste select="#f-1e1e27143ad4-INGESTING"/><storycode:paste select="#f-1e1e27143ad4-expression_statement-3"/><storycode:paste select="#f-1e1e27143ad4-expression_statement-4"/></storycode:file>


</storycode:doc>
