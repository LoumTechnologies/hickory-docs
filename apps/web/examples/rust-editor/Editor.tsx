import { useLayoutEffect, useRef } from "react";
import { MAX_INDEXED_CODE_UNITS, MAX_WRAP_UNITS, offsetAfterEdit, type CodeWrapWorker, type EditorDocument,
  type EditorSnapshot, type IndexedCodeLine, type SourceReplacement, type Span, type WrappedRow } from "./buffer";
import "./editor.css";

const ROW_HEIGHT = 18;
const OVERSCAN = 24;
const MAX_WINDOW_UNITS = 32_768;
const IMMEDIATE_WRAP_UNITS = 1024;
const MAX_WINDOWED_LINE_UNITS = 262_144;
const LINE_SHAPE_UNITS = 4096;
const HORIZONTAL_WINDOW_UNITS = 4096;
const MAX_SCROLL_WIDTH = 8_000_000;
const MAX_SCROLL_HEIGHT = 8_000_000;

export type SoftWrap = "prose" | "code";

export function RustEditor({ buffer, readOnly = false, label = "Source editor", softWrap, proseParagraphs }: {
  buffer: EditorDocument; readOnly?: boolean; label?: string; softWrap?: SoftWrap; proseParagraphs?: readonly Span[];
}) {
  const viewport = useRef<HTMLDivElement>(null);
  const spacer = useRef<HTMLDivElement>(null);
  const input = useRef<HTMLTextAreaElement>(null);
  const mounted = useRef<ReturnType<typeof mount>>();
  useLayoutEffect(() => {
    const surface = mount(buffer, viewport.current!, spacer.current!, input.current!);
    mounted.current = surface;
    return () => { mounted.current = undefined; surface.dispose(); };
  }, [buffer]);
  useLayoutEffect(() => { mounted.current?.setSoftWrap(softWrap); }, [buffer, softWrap]);
  useLayoutEffect(() => { mounted.current?.setProseParagraphs(proseParagraphs); }, [buffer, proseParagraphs]);
  return <div className="rust-editor" ref={viewport}>
    <div className="rust-editor-spacer" ref={spacer}>
      <textarea className="rust-editor-field" aria-label={label} wrap="off" spellCheck={false} readOnly={readOnly} ref={input} />
    </div>
  </div>;
}

// Workspace tabs detach these nodes temporarily without releasing their
// bounded native input window or source-relative undo transactions.
export function createRustEditorSurface(parent: HTMLElement, buffer: EditorDocument, label: string, readOnly: boolean,
                                        session?: SourceSession, onHistoryChange?: () => void) {
  const owner = parent.ownerDocument;
  const element = owner.createElement("div");
  element.className = "rust-editor";
  const spacer = owner.createElement("div");
  spacer.className = "rust-editor-spacer";
  const input = owner.createElement("textarea");
  input.className = "rust-editor-field";
  input.setAttribute("aria-label", label);
  input.wrap = "off";
  input.spellcheck = false;
  input.readOnly = readOnly;
  element.append(spacer);
  spacer.append(input);
  parent.append(element);
  let surface;
  try {
    surface = mount(buffer, element, spacer, input, session, onHistoryChange);
  } catch (error) {
    element.remove();
    throw error;
  }
  return {
    input,
    viewport: element,
    visibleRows: surface.visibleRows,
    visiblePreviewOffsets: surface.visiblePreviewOffsets,
    sourceY: surface.sourceY,
    inlineRect: surface.inlineRect,
    occurrenceRect: surface.occurrenceRect,
    caretRect: surface.caretRect,
    lineCount: surface.lineCount,
    lineLength: surface.lineLength,
    scrollToLine: surface.scrollToLine,
    blockRect: surface.blockRect,
    observePresence: (listener: () => void) => buffer.observeCarets?.(listener),
    update(name: string, readonly: boolean) {
      input.setAttribute("aria-label", name);
      input.readOnly = readonly;
      if (readonly) surface.clearSelectionGroup();
      surface.publishHistory();
    },
    history: surface.history,
    replay: surface.replayCommand,
    position: surface.position,
    positionAt: surface.positionAt,
    sourceOffsetAtPoint: surface.sourceOffsetAtPoint,
    offsetAt: surface.offsetAt,
    isComposing: surface.isComposing,
    reveal: surface.revealLocation,
    captureNavigationViewport: surface.captureNavigationViewport,
    restoreNavigationViewport: surface.restoreNavigationViewport,
    selection: surface.selection,
    setSoftWrap: surface.setSoftWrap,
    setProseParagraphs: surface.setProseParagraphs,
    get softWrap() { return surface.softWrap; },
    selectRange: surface.selectRange,
    selectMatches: surface.selectMatches,
    selectRectangle: surface.selectRectangle,
    addCursor: surface.addCursor,
    groupActive: surface.groupActive,
    replaceMatch: surface.replaceMatch,
    replaceMatches: surface.replaceMatches,
    setSourceInput: surface.setSourceInput,
    setInputPlanner: surface.setInputPlanner,
    get interaction() { return surface.interaction; },
    detach() {
      if (!surface.suspend()) return false;
      element.remove();
      return true;
    },
    attach(next: HTMLElement) {
      next.append(element);
      surface.resume();
    },
    session: surface.session,
    dispose() { surface.dispose(); element.remove(); },
  };
}

interface Selection extends Span {
  direction: "forward" | "backward" | "none";
  upstream?: true;
}

type SelectionTarget = Span & Partial<Pick<Selection, "direction" | "upstream">>;
interface SelectionGroup {
  ranges: readonly Selection[];
  primary: number;
  goalColumn?: number;
}
const SOURCE_SELECTION_LIMIT = 256;

interface SourceChange { at: number; removed: string; inserted: string }

interface SourceEdit {
  changes: readonly SourceChange[];
  before: Selection;
  after: Selection;
  onReplay?: (backward: boolean) => void;
  groupBefore?: SelectionGroup;
  groupAfter?: SelectionGroup;
}

type InputPlan = {
  change: SourceChange | null;
  selection: Selection;
  isolate?: boolean;
  applied?: (committed: readonly SourceChange[]) => void;
};
type InputPlanner = (change: SourceChange, before: Selection, after: Selection, kind?: string) => InputPlan | undefined;

type SourceInput = (change: SourceChange, after: Span) => {
  changes: readonly SourceChange[];
  selection: Span;
  onReplay?: SourceEdit["onReplay"];
  applied: () => void;
} | false | undefined;

interface SoftBreak { at: number; indent: number }

class TextWindow {
  readonly text: string;
  readonly crlf: number[] = [];
  private readonly rawText: string;
  private readonly seams: { offset: number; start: number; end: number }[] = [];

  constructor(readonly first: number, readonly last: number, readonly start: number, private readonly raw: string,
    private readonly clippedCRLF: boolean, breaks: SoftBreak[] = [], folds: number[] = [], leadingIndent = 0) {
    this.rawText = raw.replace(/\r\n|\r/g, (ending, offset: number) => {
      if (ending === "\r") return "\u240d";
      this.crlf.push(offset - this.crlf.length);
      return "\n";
    });
    // CRLF is already one display unit. Replace that one unit with a space;
    // either side still maps to the original two-unit authored ending.
    let display = this.rawText;
    if (folds.length) {
      const chars = display.split("");
      for (const at of folds) {
        const local = this.rawLocal(at);
        if (local !== undefined && chars[local] === "\n") chars[local] = " ";
      }
      display = chars.join("");
    }
    const pieces: string[] = [];
    let prior = 0;
    let added = leadingIndent;
    if (leadingIndent) {
      pieces.push(" ".repeat(leadingIndent));
      this.seams.push({ offset: 0, start: 0, end: leadingIndent });
    }
    for (const { at, indent } of breaks) {
      const offset = this.rawLocal(at);
      if (offset === undefined || offset <= prior || offset >= this.rawText.length) continue;
      const marker = "\n" + " ".repeat(indent);
      const start = offset + added;
      this.seams.push({ offset, start, end: start + marker.length });
      pieces.push(display.slice(prior, offset), marker);
      prior = offset;
      added += marker.length;
    }
    this.text = this.seams.length ? pieces.join("") + display.slice(prior) : display;
  }

  projected(snapshot: EditorSnapshot, breaks: SoftBreak[], folds: number[], leadingIndent = 0): TextWindow {
    if (!breaks.length && !folds.length && !leadingIndent) return this;
    const projected = new TextWindow(this.first, this.last, this.start, this.raw, this.clippedCRLF, breaks, folds, leadingIndent);
    if (projected.text.length <= MAX_WINDOW_UNITS) return projected;
    const cut = MAX_WINDOW_UNITS - Number(isInsidePair(projected.text, MAX_WINDOW_UNITS));
    return readWindow(snapshot, this.first, this.start, projected.source(cut))
      .projected(snapshot, breaks, folds, leadingIndent);
  }

  seam(offset: number) {
    const seam = this.lastSeam(offset, "start");
    return seam && offset <= seam.end ? seam : undefined;
  }

  source(offset: number): number {
    const seam = this.lastSeam(offset, "start");
    return this.rawSource(seam ? seam.offset + Math.max(0, offset - seam.end) : offset);
  }

  private rawSource(offset: number): number {
    let low = 0;
    let high = this.crlf.length;
    while (low < high) {
      const middle = (low + high) >>> 1;
      if (this.crlf[middle] < offset) low = middle + 1;
      else high = middle;
    }
    return this.start + offset + low;
  }

  private rawLocal(offset: number): number | undefined {
    let low = 0;
    let high = this.rawText.length;
    while (low < high) {
      const middle = (low + high) >>> 1;
      if (this.rawSource(middle) < offset) low = middle + 1;
      else high = middle;
    }
    return this.rawSource(low) === offset ? low : undefined;
  }

  local(offset: number, beforeSeam = false): number | undefined {
    const raw = this.rawLocal(offset);
    if (raw === undefined) return;
    const seam = this.lastSeam(raw - Number(beforeSeam), "offset");
    return seam ? seam.end + raw - seam.offset : raw;
  }

  private lastSeam(value: number, key: "start" | "offset") {
    let low = 0, high = this.seams.length;
    while (low < high) {
      const mid = (low + high) >>> 1;
      if (this.seams[mid][key] <= value) low = mid + 1;
      else high = mid;
    }
    return this.seams[low - 1];
  }

  replacement(text: string): string {
    return this.crlf.length || this.clippedCRLF ? text.replace(/\n/g, "\r\n") : text;
  }
}

function windowAt(snapshot: EditorSnapshot, first: number, count: number, top = first,
  focus?: { row: number; offset: number }, keepVisibleLine = false): TextWindow {
  const last = Math.min(snapshot.lines - 1, first + count - 1);
  let start = snapshot.line(first)?.start ?? 0;
  const visible = snapshot.line(top);
  if (visible && (visible.start - start >= MAX_WINDOW_UNITS - 2
    || keepVisibleLine && visible.end - start > MAX_WINDOW_UNITS && visible.end - visible.start <= MAX_WRAP_UNITS + 2)) {
    first = top;
    start = visible.start;
  }
  if (focus) {
    const line = snapshot.line(focus.row);
    if (line && focus.offset - start >= MAX_WINDOW_UNITS - 2) {
      first = focus.row;
      start = Math.max(line.start, focus.offset - (MAX_WINDOW_UNITS >>> 1));
      // Place a synthetic start on a Unicode scalar boundary.
      if (snapshot.lineAt(start) === undefined) start++;
    }
  }
  return readWindow(snapshot, first, start, Math.min(snapshot.line(last)?.end ?? snapshot.length, start + MAX_WINDOW_UNITS));
}

function readWindow(snapshot: EditorSnapshot, first: number, start: number, end: number): TextWindow {
  let raw = snapshot.read({ start, end }) ?? snapshot.read({ start, end: end - 1 }) ?? "";
  if (raw.startsWith("\n") && start > 0 && snapshot.read({ start: start - 1, end: start }) === "\r") {
    start++;
    raw = raw.slice(1);
  }
  if (raw.endsWith("\r") && snapshot.read({ start: start + raw.length, end: start + raw.length + 1 }) === "\n") {
    raw = raw.slice(0, -1);
  }
  const firstEnd = snapshot.line(first)?.end ?? 0;
  const clippedCRLF = start + raw.length < firstEnd
    && snapshot.read({ start: firstEnd - 2, end: firstEnd }) === "\r\n";
  return new TextWindow(first, snapshot.lineAt(start + raw.length) ?? first, start, raw, clippedCRLF);
}

function isInsidePair(text: string, offset: number): boolean {
  const before = text.charCodeAt(offset - 1);
  const after = text.charCodeAt(offset);
  return before >= 0xd800 && before <= 0xdbff && after >= 0xdc00 && after <= 0xdfff;
}

export function changedSpan(before: string, after: string, targeted?: Span): { old: Span; text: string } {
  if (targeted && targeted.start >= 0 && targeted.start <= targeted.end && targeted.end <= before.length) {
    const end = after.length - (before.length - targeted.end);
    if (end >= targeted.start && end <= after.length
      && before.slice(0, targeted.start) === after.slice(0, targeted.start)
      && before.slice(targeted.end) === after.slice(end)
      && !isInsidePair(before, targeted.start) && !isInsidePair(before, targeted.end)
      && !isInsidePair(after, targeted.start) && !isInsidePair(after, end)) {
      return { old: targeted, text: after.slice(targeted.start, end) };
    }
  }
  let start = 0;
  const common = Math.min(before.length, after.length);
  while (start < common && before[start] === after[start]) start++;
  if (isInsidePair(before, start) || isInsidePair(after, start)) start--;

  let suffix = 0;
  while (suffix < common - start && before[before.length - suffix - 1] === after[after.length - suffix - 1]) {
    suffix++;
  }
  if (isInsidePair(before, before.length - suffix) || isInsidePair(after, after.length - suffix)) suffix--;
  return {
    old: { start, end: before.length - suffix },
    text: after.slice(start, after.length - suffix),
  };
}

interface SourceViewport { selection: Selection; top: number; left: number; inputLeft: number; logicalTop?: number }
interface SourceSession { viewport: SourceViewport; undo: SourceEdit[]; redo: SourceEdit[] }

interface WrappedParagraph extends Span {
  first: number;
  last: number;
  starts: number[];
  breaks: SoftBreak[];
}

function wrappedPart(breaks: readonly SoftBreak[], offset: number) {
  let low = 0, high = breaks.length;
  while (low < high) {
    const middle = (low + high) >>> 1;
    if (breaks[middle].at <= offset) low = middle + 1;
    else high = middle;
  }
  return low;
}

class SoftRowIndex {
  readonly breaks = new Map<number, SoftBreak[]>();
  readonly paragraphs = new Map<number, WrappedParagraph>();
  private readonly prefix = new Map<number, number>();

  constructor(readonly lines: number) {}

  add(line: number, breaks: SoftBreak[]) {
    if (!breaks.length || this.breaks.has(line)) return;
    this.breaks.set(line, breaks);
    this.adjust(line, breaks.length);
  }

  remove(line: number) {
    const breaks = this.breaks.get(line);
    if (!breaks) return;
    this.breaks.delete(line);
    this.adjust(line, -breaks.length);
  }

  addParagraph(paragraph: WrappedParagraph) {
    if (this.paragraphs.has(paragraph.first)) return;
    const { first, last, breaks } = paragraph;
    this.adjust(first, breaks.length);
    for (let line = first; line <= last; line++) {
      this.paragraphs.set(line, paragraph);
      if (line !== first) this.adjust(line, -1);
    }
  }

  private adjust(line: number, difference: number) {
    if (!difference) return;
    for (let index = line + 1; index <= this.lines; index += (index & -index) >>> 0) {
      this.prefix.set(index, (this.prefix.get(index) ?? 0) + difference);
    }
  }

  top(line: number): number {
    let rows = line;
    for (let index = line; index > 0; index -= (index & -index) >>> 0) {
      rows += this.prefix.get(index) ?? 0;
    }
    return rows * ROW_HEIGHT;
  }

  lineAt(y: number): number {
    let low = 0, high = this.lines;
    while (low + 1 < high) {
      const mid = low + Math.floor((high - low) / 2);
      if (this.top(mid) <= y) low = mid;
      else high = mid;
    }
    return low;
  }
}

function mount(buffer: EditorDocument, viewport: HTMLDivElement, spacer: HTMLDivElement, input: HTMLTextAreaElement,
               initially?: SourceSession, onHistoryChange?: () => void) {
  let snapshot = buffer.snapshot();
  let window = windowAt(snapshot, 0, 1);
  let parked: Selection | undefined;
  let selectionGroup: SelectionGroup | undefined;
  let composing = false;
  let compositionSelection: { source: Selection; local?: Span } | undefined;
  let verticalGoal: { column: number; x?: number; inSource: boolean } | undefined;
  let pending: (Selection & { kind: string }) | undefined;
  let detached = initially?.viewport;
  const undo = initially?.undo ?? [];
  const redo = initially?.redo ?? [];
  let historyRun: { edit: SourceEdit; kind: string } | undefined;
  let interaction = 0;
  let publishedHistory = 0;

  function history() {
    const enabled = !detached && !composing && !input.readOnly;
    return {
      sourceUndo: enabled && (buffer.localHistory?.canReplay(true) ?? undo.length > 0),
      sourceRedo: enabled && (buffer.localHistory?.canReplay(false) ?? redo.length > 0),
    };
  }
  function publishHistory() {
    if (!onHistoryChange) return;
    const { sourceUndo, sourceRedo } = history();
    const next = Number(sourceUndo) + 2 * Number(sourceRedo);
    if (next === publishedHistory) return;
    publishedHistory = next;
    onHistoryChange();
  }
  const overlay = document.createElement("div");
  overlay.className = "rust-editor-presence";
  overlay.setAttribute("aria-hidden", "true");
  const measure = document.createElement("span");
  measure.className = "rust-editor-caret-measure";
  const wrapMeasure = measure.cloneNode() as HTMLSpanElement;
  Object.assign(wrapMeasure.style, { position: "fixed", left: "0", top: "0" });
  const fontProbe = measure.cloneNode() as HTMLSpanElement;
  fontProbe.style.width = "max-content";
  fontProbe.textContent = "0".repeat(32);
  let inlineMeasure: HTMLSpanElement | undefined;
  let measuredInline: { window: TextWindow; row: number; node: Text } | undefined;
  const graphemes = typeof Intl.Segmenter === "function" ? new Intl.Segmenter(undefined, { granularity: "grapheme" }) : undefined;
  const groupMarks = document.createElement("div");
  overlay.append(measure, wrapMeasure, fontProbe, groupMarks);
  spacer.append(overlay);
  let fontProbeWidth = fontProbe.getBoundingClientRect().width;
  const presence = buffer.remoteCarets ? overlay : undefined;
  const markers = new Map<number, HTMLElement>();
  let caretFrame: number | undefined;
  let hasCaret = false;
  const view = input.ownerDocument.defaultView!;
  const geckoHistory = view.navigator.userAgent.includes("Firefox/");
  const webkitHistory = view.navigator.userAgent.includes("AppleWebKit/")
    && !/(Chrome|Chromium|Edg|OPR)\//.test(view.navigator.userAgent);
  let horizontal: { row: number; scale: number; startX: number; position: number; nativeLeft: number } | undefined;
  let verticalSlice: { row: number; firstPart: number; lastPart: number; y: number } | undefined;
  let columnWidth: number | undefined;
  let drag: { id: number; x: number; y: number; anchor?: number } | undefined;
  let dragFrame: number | undefined;
  let nativeMove: { base: EditorSnapshot; before: Selection; text: string; landed: boolean;
    refused?: boolean; deletion?: { window: TextWindow; range: Span; value: string }; insertion?: number } | undefined;
  let softWrap: SoftWrap | undefined;
  let requestedSoftWrap: SoftWrap | undefined;
  let wrapRows: SoftRowIndex | undefined;
  let wrapAnchor: { row: number; inset: number; source?: number } | undefined;
  let wrapWidth = 0;
  const wrapCache = new Map<string, SoftBreak[]>();
  const longWrapCache = new Map<string, SoftBreak[]>();
  const sliceAdvances = new Map<string, Float64Array>();
  let windowedWrapCache: { raw: string; relative: SoftBreak[] } | undefined;
  const attemptedWindowedLines = new Set<number>();
  let longWrapFrame: number | undefined;
  let measuringLongWrapRow: number | undefined;
  let windowedCode: IndexedCodeLine | undefined;
  let codeContext: IndexedCodeLine | null | undefined;
  let codeWorker: CodeWrapWorker | null | undefined;
  let codeWorkerTimer: number | undefined;
  let requestedCodeWindow: Span | undefined;
  let largeCodeWindow: { range: Span; index: IndexedCodeLine } | undefined;
  let pendingCodeWindow: { range: Span; packet: Uint32Array } | undefined;
  const contextualWrapCache = new Map<number, SoftBreak[]>();
  let longWrapAnchor: { row: number; offset: number; inset: number; caret?: number; fallbackTop?: number } | undefined;
  let paragraphs: readonly Span[] | undefined;
  let requestedParagraphs: readonly Span[] | undefined;

  const layoutTop = (line: number) => wrapRows?.top(line) ?? line * ROW_HEIGHT;
  const lineTop = (line: number) => {
    const group = wrapRows?.paragraphs.get(line);
    return group ? paragraphSlice(group, group.starts[line - group.first]).y : layoutTop(line);
  };
  const logicalAt = (y: number) => wrapRows?.lineAt(y) ?? Math.max(0, Math.floor(y / ROW_HEIGHT));
  const displayHeight = () => Math.max(viewport.clientHeight, lineTop(snapshot.lines));
  let verticalScale = 1;
  let physicalTop = 0;
  let retainedTop = 0;
  let nativeInputTop = 0;
  const verticalViewport = {
    get top() {
      return viewport.scrollTop === physicalTop ? retainedTop : viewport.scrollTop * verticalScale;
    },
    set top(value: number) {
      const target = Math.max(0, Math.min(displayHeight() - viewport.clientHeight, value));
      const physical = target / verticalScale;
      viewport.scrollTop = physical;
      physicalTop = viewport.scrollTop;
      retainedTop = Math.abs(physicalTop - physical) <= 1 ? target : physicalTop * verticalScale;
      rebaseNativeTop();
    },
  };
  const nativeY = (y: number) => y - verticalViewport.top + viewport.scrollTop;
  function rebaseNativeTop() { input.style.top = `${nativeY(nativeInputTop)}px`; }
  function setNativeTop(y: number) { nativeInputTop = y; rebaseNativeTop(); }
  function updateScrollHeight() {
    const top = verticalViewport.top;
    const logicalHeight = displayHeight();
    const physicalHeight = Math.min(MAX_SCROLL_HEIGHT, logicalHeight);
    verticalScale = Math.max(1, (logicalHeight - viewport.clientHeight) / Math.max(1, physicalHeight - viewport.clientHeight));
    spacer.style.height = `${physicalHeight}px`;
    // An overscanned native window must not extend the physical scroll range.
    spacer.style.overflow = verticalScale > 1 ? "clip" : "";
    verticalViewport.top = top;
  }
  function wheel(event: WheelEvent) {
    if (verticalScale <= 1 || composing || event.ctrlKey || !event.deltaY) return;
    const unit = event.deltaMode === 1 ? ROW_HEIGHT : event.deltaMode === 2 ? viewport.clientHeight : 1;
    const before = verticalViewport.top;
    verticalViewport.top += event.deltaY * unit;
    if (verticalViewport.top !== before) {
      // Preventing the vertical default also suppresses a diagonal wheel's X.
      if (event.deltaX) (horizontal ? viewport : input).scrollLeft += event.deltaX * unit;
      event.preventDefault();
    }
  }


  function paragraphSlice(group: WrappedParagraph, offset: number) {
    const part = wrappedPart(group.breaks, offset);
    return { start: group.breaks[part - 1]?.at ?? group.start, end: group.breaks[part]?.at ?? group.end,
      y: layoutTop(group.first) + part * ROW_HEIGHT, continuation: part > 0 };
  }

  function visualSlice(row: number, offset: number, upstream = false) {
    const search = offset - Number(upstream);
    const group = wrapRows?.paragraphs.get(row);
    if (group) return paragraphSlice(group, search);
    const span = snapshot.line(row);
    if (!span) return undefined;
    const breaks = wrapRows?.breaks.get(row) ?? [];
    const part = wrappedPart(breaks, search);
    return { start: breaks[part - 1]?.at ?? span.start, end: breaks[part]?.at ?? contentEnd(span),
      y: layoutTop(row) + part * ROW_HEIGHT, continuation: part > 0 };
  }

  function visualSliceAtY(row: number, y: number) {
    const line = snapshot.line(row);
    if (!line) return undefined;
    const group = wrapRows?.paragraphs.get(row);
    const breaks = group?.breaks ?? wrapRows?.breaks.get(row) ?? [];
    const part = Math.max(0, Math.min(breaks.length, Math.floor((y - layoutTop(group?.first ?? row)) / ROW_HEIGHT)));
    return { start: breaks[part - 1]?.at ?? group?.start ?? line.start,
      end: breaks[part]?.at ?? group?.end ?? contentEnd(line),
      y: layoutTop(group?.first ?? row) + part * ROW_HEIGHT, continuation: part > 0 };
  }

  function paragraphAt(line: number) {
    if (softWrap !== "prose" || !paragraphs?.length) return undefined;
    const at = snapshot.line(line)?.start;
    if (at === undefined) return undefined;
    let low = 0, high = paragraphs.length;
    while (low < high) {
      const mid = (low + high) >>> 1;
      if (paragraphs[mid].start <= at) low = mid + 1;
      else high = mid;
    }
    const span = paragraphs[low - 1];
    if (!span || at >= span.end || span.end - span.start > 2048) return undefined;
    const first = snapshot.lineAt(span.start), last = snapshot.lineAt(span.end);
    if (first === undefined || last === undefined || last <= first || last - first >= 16
      || snapshot.line(first)?.start !== span.start) return undefined;
    const tail = snapshot.line(last);
    return tail && contentEnd(tail) === span.end ? { ...span, first, last } : undefined;
  }

  function nativePartStart(offset: number, continuation: boolean) {
    const local = window.local(offset);
    if (!continuation || local === undefined) return local;
    const seam = window.seam(local);
    return seam ? seam.start + Number(seam.offset !== 0) : local;
  }

  // A source edit is not a reason to discard the paragraph layout. Map
  // unaffected paragraphs immediately; only reclassify the edited paragraph
  // locally while its authoritative Markdown parse runs in the worker.
  function visibleParagraphsAfterEdit(edits: readonly (SourceReplacement & { expected: string })[]) {
    if (softWrap !== "prose" || !paragraphs?.length || edits.length !== 1) return undefined;
    const edit = edits[0];
    const delta = edit.text.length - (edit.end - edit.start);
    const carried: Span[] = [];
    for (const group of paragraphs) {
      if (group.end < edit.start) carried.push(group);
      else if (edit.end < group.start) carried.push({ start: group.start + delta, end: group.end + delta });
      else if (group.start <= edit.start && edit.end <= group.end) {
        const old = snapshot.read(group);
        if (old === undefined || group.end + delta - group.start > 2048) continue;
        const fresh = old.slice(0, edit.start - group.start) + edit.text + old.slice(edit.end - group.start);
        let start = 0, at = 0, count = 0, last = 0;
        const flush = () => {
          if (count > 1) carried.push({ start: group.start + start, end: group.start + last });
          count = 0;
        };
        for (const raw of fresh.split("\n")) {
          const row = raw.replace(/\r$/, "");
          // Structural and explicit breaks are never provisionally joined.
          if (!row.trim() || /^\s*(?:#|>|[+*-]\s|\d+[.)]\s|[`~]{3}|<|[-=_*]{3})/.test(row) ||
              /[|<]/.test(row) || (/[\r\n]/.test(edit.text + edit.expected) && /(?: {2}|\\)$/.test(row))) flush();
          else {
            if (!count) start = at;
            count++;
            last = at + row.length;
            if (count === 16) flush();
          }
          at += raw.length + 1;
        }
        flush();
      }
    }
    return carried.length ? carried : undefined;
  }

  // The index owns one exact revision. A row's spelling cannot tell us
  // whether a preceding line opened a block comment or a raw string.
  function currentCodeContext(span: Span): IndexedCodeLine | undefined {
    if (softWrap !== "code" || snapshot.lines <= 1) return;
    if (snapshot.length > MAX_INDEXED_CODE_UNITS) {
      return codeWindowCovers(largeCodeWindow?.range, span) ? largeCodeWindow?.index : undefined;
    }
    if (codeContext === undefined) {
      codeContext = snapshot.indexCodeLine({ start: 0, end: snapshot.length }) ?? null;
    }
    return codeContext ?? undefined;
  }

  function codeWindowCovers(outer: Span | undefined, inner: Span) {
    return outer && inner.start >= outer.start && inner.end <= outer.end;
  }

  function requestCodeWindow(top: number, visible: number) {
    if (softWrap !== "code" || detached || snapshot.length <= MAX_INDEXED_CODE_UNITS
      || snapshot.lines <= 1 || input.clientWidth <= 28 || codeWorker === null) return;
    let range: Span | undefined;
    for (let line = top; line < Math.min(snapshot.lines, top + visible + OVERSCAN); line++) {
      const span = snapshot.line(line);
      if (!span || span.end - span.start > MAX_INDEXED_CODE_UNITS) {
        if (range) break;
        continue;
      }
      if (range && span.end - range.start > MAX_INDEXED_CODE_UNITS) break;
      range = { start: range?.start ?? span.start, end: span.end };
      if (line >= top + visible - 1 && codeWindowCovers(largeCodeWindow?.range, range)) return;
    }
    if (!range || range.start === range.end || codeWindowCovers(largeCodeWindow?.range, range)
      || codeWindowCovers(requestedCodeWindow, range)) return;
    requestedCodeWindow = range;
    if (codeWorker) { codeWorker.request(range); return; }
    if (codeWorkerTimer !== undefined) return;
    const source = snapshot;
    codeWorkerTimer = view.setTimeout(() => {
      codeWorkerTimer = undefined;
      const worker = source.startCodeWrapWorker((range, packet) => {
        if (source !== snapshot || !packet || requestedCodeWindow?.start !== range.start
          || requestedCodeWindow.end !== range.end) return;
        pendingCodeWindow = { range, packet };
        applyCodeWindow();
      });
      codeWorker = worker ?? null;
      if (requestedCodeWindow) worker?.request(requestedCodeWindow);
    }, 80);
  }

  function applyCodeWindow() {
    if (composing || detached || !pendingCodeWindow || !wrapRows) return;
    const { range, packet } = pendingCodeWindow;
    pendingCodeWindow = undefined;
    if (requestedCodeWindow?.start !== range.start || requestedCodeWindow.end !== range.end) return;
    const index = snapshot.importCodeWindow(range, packet);
    if (!index) return;
    const old = largeCodeWindow;
    const top = logicalAt(verticalViewport.top);
    const inset = verticalViewport.top - lineTop(top);
    const selection = selected();
    const fragment = visualSliceAtY(top, verticalViewport.top);
    retainLongWrapAnchor(top, inset);
    cancelLongWrap();
    for (let line = snapshot.lineAt(range.start) ?? 0; line < snapshot.lines; line++) {
      const span = snapshot.line(line);
      if (!span || span.start >= range.end) break;
      if (codeWindowCovers(old?.range, span)) continue;
      wrapRows.remove(line);
      attemptedWindowedLines.delete(line);
    }
    largeCodeWindow = { range, index };
    old?.index.close();
    wrapAnchor = { row: top, inset, source: fragment?.start };
    install(selection, true);
  }

  function cacheContextualWrap(line: number, breaks: SoftBreak[]) {
    if (contextualWrapCache.size >= 512) contextualWrapCache.delete(contextualWrapCache.keys().next().value!);
    contextualWrapCache.set(line, breaks);
  }

  function releaseCodeContext() {
    codeContext?.close();
    codeContext = undefined;
    codeWorker?.close();
    codeWorker = undefined;
    if (codeWorkerTimer !== undefined) view.clearTimeout(codeWorkerTimer);
    codeWorkerTimer = undefined;
    requestedCodeWindow = pendingCodeWindow = undefined;
    largeCodeWindow?.index.close();
    largeCodeWindow = undefined;
    contextualWrapCache.clear();
  }

  function renewWrapIndex(provisional?: readonly Span[]) {
    paragraphs = requestedParagraphs = provisional;
    longWrapAnchor = undefined;
    attemptedWindowedLines.clear();
    cancelLongWrap();
    releaseCodeContext();
    if (!wrapRows) return;
    const row = Math.min(snapshot.lines - 1, logicalAt(verticalViewport.top));
    const inset = Math.max(0, verticalViewport.top - lineTop(row));
    wrapRows = new SoftRowIndex(snapshot.lines);
    if (detached) return;
    wrapAnchor = { row, inset };
    updateScrollHeight();
    verticalViewport.top = lineTop(row);
  }

  function setProseParagraphs(next?: readonly Span[]) {
    requestedParagraphs = next;
    if (composing || paragraphs === next) return;
    const row = logicalAt(verticalViewport.top);
    const inset = verticalViewport.top - layoutTop(row);
    paragraphs = next;
    if (softWrap !== "prose" || detached) return;
    retainLongWrapAnchor(row, inset);
    attemptedWindowedLines.clear();
    cancelLongWrap();
    wrapRows = new SoftRowIndex(snapshot.lines);
    wrapAnchor = { row, inset };
    install(selected(), true);
  }

  function releaseWrapMeasurement() {
    if (longWrapFrame !== undefined) view.cancelAnimationFrame(longWrapFrame);
    longWrapFrame = undefined;
    wrapMeasure.replaceChildren();
  }

  function cancelLongWrap() {
    releaseWrapMeasurement();
    windowedCode?.close();
    windowedCode = undefined;
    measuringLongWrapRow = undefined;
  }

  function longWrapRowIsVisible(row: number) {
    const y = lineTop(row);
    return y + ROW_HEIGHT > verticalViewport.top && y < verticalViewport.top + viewport.clientHeight;
  }

  function beginLongWrap(row: number) {
    const pending = measuringLongWrapRow;
    if (pending !== undefined) {
      if (pending === row || longWrapRowIsVisible(pending) || !longWrapRowIsVisible(row)) return false;
      if (longWrapAnchor?.row === pending) longWrapAnchor = undefined;
      cancelLongWrap();
    }
    measuringLongWrapRow = row;
    return true;
  }

  function slicedAdvance(raw: string) {
    // In the fixed-width editor font, ASCII spaces separate these glyph
    // runs even when a quoted string contains emoji from a fallback font.
    if (!/^[\x20-\x7e\u{1f300}-\u{1faff}\ufe0f\u200d]+$/u.test(raw)) return measureRow(raw, wrapMeasure);
    let start = 0, end = 0, prefix = 0;
    let slice = "";
    let cached: Float64Array | undefined;
    let measure: ((offset: number) => number) | undefined;
    function localAdvance(offset: number) {
      if (offset === 0) return 0;
      const known = cached?.[offset];
      if (known !== undefined && !Number.isNaN(known)) return known;
      const width = (measure ??= measureRow(slice, wrapMeasure))(offset);
      if (cached) cached[offset] = width;
      return width;
    }
    return (offset: number) => {
      while (offset > end) {
        prefix += localAdvance(end - start);
        start = end;
        const maximum = start + 1023;
        const space = raw.lastIndexOf(" ", maximum);
        if (maximum >= raw.length) end = raw.length;
        else if (space >= start + 512) end = space + 1;
        else {
          const next = raw.indexOf(" ", maximum);
          end = next < 0 ? raw.length : next + 1;
        }
        slice = raw.slice(start, end);
        measure = undefined;
        cached = sliceAdvances.get(slice);
        if (!cached && slice.length <= 1024) {
          if (sliceAdvances.size >= 64) sliceAdvances.delete(sliceAdvances.keys().next().value!);
          cached = new Float64Array(slice.length + 1).fill(NaN);
          sliceAdvances.set(slice, cached);
        }
      }
      return prefix + localAdvance(offset - start);
    };
  }

  // Measure the same DOM ranges as the short-line path. Give each frame a
  // small budget and keep the measuring node independent of hit testing.
  function measureDeferredWrap(raw: string, range: Span, width: number, kind: SoftWrap,
    completed: (rows: WrappedRow[] | undefined, indent: number) => void, codeIndex?: IndexedCodeLine) {
    if (longWrapFrame !== undefined) return;
    const source = snapshot;
    const advance = slicedAdvance(raw);
    const advances = new Float64Array(range.end - range.start + 1);
    const indent = kind === "code" ? 2 : 0;
    const indentWidth = indent ? measureRow(" ".repeat(indent))(indent) : 0;
    const edges = codeIndex ? codeIndex.offsets(range) : kind === "code" ? source.codeWrapOffsets(range) : undefined;
    if (codeIndex && !edges?.length) { completed(undefined, indent); return; }
    let index = 0;
    let previous = 0;
    const count = edges?.length ?? raw.length;
    const frame = () => {
      longWrapFrame = undefined;
      if (detached || source !== snapshot || softWrap !== kind || width !== input.clientWidth - 4) {
        cancelLongWrap();
        return;
      }
      if (composing) { longWrapFrame = view.requestAnimationFrame(frame); return; }
      const deadline = view.performance.now() + 3;
      const limit = Math.min(count, index + 512);
      do {
        const offset = edges?.[index] ?? index + 1;
        advances.fill(advances[previous], previous + 1, offset);
        const displayedOffset = Math.min(offset, raw.length);
        advances[offset] = isInsidePair(raw, displayedOffset) ? advances[previous] : advance(displayedOffset);
        previous = offset;
        index++;
      } while (index < limit && view.performance.now() < deadline);
      if (index < count) { longWrapFrame = view.requestAnimationFrame(frame); return; }

      releaseWrapMeasurement();
      const rows = source.wrap(range, { width, kind, indent: indentWidth, indexedCode: codeIndex }, () => advances);
      completed(rows, indent);
    };
    longWrapFrame = view.requestAnimationFrame(frame);
  }

  function prepareLongWrap(raw: string, line: number, range: Span, width: number, kind: SoftWrap,
    context?: IndexedCodeLine) {
    measureDeferredWrap(raw, range, width, kind, (rows, indent) => {
      const relative = rows?.slice(0, -1).map(row => ({ at: row.next - range.start, indent })) ?? [];
      if (context) cacheContextualWrap(line, relative);
      else {
        if (longWrapCache.size >= 16) longWrapCache.delete(longWrapCache.keys().next().value!);
        longWrapCache.set(raw, relative);
      }
      measuringLongWrapRow = undefined;
      publishLongWrap(line, { start: range.start, end: range.start + raw.length }, relative.length > 0);
    }, context);
  }

  function publishLongWrap(line: number, range: Span, wrapped: boolean, windowed?: SoftBreak[]) {
    const selection = selected();
    const caret = selection.direction === "backward" ? selection.start : selection.end;
    const top = lineTop(line);
    const anchor = longWrapAnchor?.row === line && longWrapAnchor.fallbackTop !== undefined
      && Math.abs(verticalViewport.top - longWrapAnchor.fallbackTop) < 1
      ? longWrapAnchor : undefined;
    if (longWrapAnchor?.row === line) longWrapAnchor = undefined;
    const wasVisible = anchor ? anchor.caret === caret : caret >= range.start && caret <= range.end && top + ROW_HEIGHT > verticalViewport.top
      && top < verticalViewport.top + viewport.clientHeight;
    if (windowed?.length && wrapRows) {
      const scrollY = verticalViewport.top;
      const readingRow = logicalAt(scrollY);
      const oldTop = lineTop(readingRow);
      wrapRows.add(line, windowed);
      const shift = lineTop(readingRow) - oldTop;
      if (shift) {
        updateScrollHeight();
        verticalViewport.top = scrollY + shift;
      }
    }
    install(selection, true, wasVisible);
    if (wrapped && (anchor || wasVisible)) input.scrollLeft = 0;
    if (anchor) {
      const y = visualSlice(line, anchor.offset)?.y;
      const caretY = wasVisible ? visualSlice(line, caret, selection.upstream)?.y : undefined;
      if (y !== undefined) {
        verticalViewport.top = caretY === undefined ? y + anchor.inset
          : Math.min(caretY, Math.max(y + anchor.inset, caretY + ROW_HEIGHT - viewport.clientHeight));
        if (verticalSlice) install(selection);
      }
    }
    scheduleCarets();
  }

  function prepareWindowedLine(line: number, span: Span) {
    const width = input.clientWidth - 4;
    const kind = softWrap;
    if (!kind || detached || width <= 24 || attemptedWindowedLines.has(line)
      || span.end - span.start > MAX_WINDOWED_LINE_UNITS || !beginLongWrap(line)) return false;
    const content = contentEnd(span);
    const source = snapshot;
    const begin = () => {
      longWrapFrame = undefined;
      if (detached || source !== snapshot || softWrap !== kind || width !== input.clientWidth - 4) {
        cancelLongWrap();
        return;
      }
      if (composing) { longWrapFrame = view.requestAnimationFrame(begin); return; }
      const context = currentCodeContext(span);
      layoutWindowedLine(line, span.start, context ? span.end : content, content, source, kind, width, context);
    };
    longWrapFrame = view.requestAnimationFrame(begin);
    return true;
  }

  function layoutWindowedLine(line: number, first: number, end: number, content: number, source: EditorSnapshot,
    kind: SoftWrap, width: number, context?: IndexedCodeLine) {
    const range = { start: first, end };
    const cached = context ? undefined : windowedWrapCache;
    const raw = cached?.raw.length === end - first ? source.read(range) : undefined;
    if (raw !== undefined && cached?.raw === raw) {
      attemptedWindowedLines.add(line);
      const rows = cached.relative.map(point => ({ at: first + point.at, indent: point.indent }));
      measuringLongWrapRow = undefined;
      publishLongWrap(line, range, rows.length > 0, rows);
      return;
    }
    windowedCode = kind === "code" && !context ? source.indexCodeLine(range) : undefined;
    const index = context ?? windowedCode;
    const finish = (rows?: SoftBreak[]) => {
      attemptedWindowedLines.add(line);
      cancelLongWrap();
      if (!rows) return;
      const text = context ? undefined : raw ?? source.read(range);
      if (text !== undefined) {
        windowedWrapCache = { raw: text, relative: rows.map(point => ({ at: point.at - first, indent: point.indent })) };
      }
      publishLongWrap(line, { start: first, end: content }, rows.length > 0, rows);
    };
    if (kind === "code" && !index) { finish(); return; }
    const breaks: SoftBreak[] = [];
    const next = (start: number) => {
      // Include the authored line ending in the final window, even when
      // it falls just beyond the display text's measurement budget.
      let limit = start + LINE_SHAPE_UNITS >= content ? end : start + LINE_SHAPE_UNITS;
      if (index) limit = index.windowEnd(limit) ?? start;
      else if (source.lineAt(limit) === undefined) limit--;
      if (limit <= start) { finish(); return; }
      let raw = source.read({ start, end: Math.min(limit, content) });
      if (!index && raw && limit < end && graphemes) {
        const cluster = graphemes.segment(raw).containing(raw.length - 1);
        if (cluster) {
          raw = raw.slice(0, cluster.index);
          limit = start + raw.length;
        }
      }
      if (!raw) { finish(); return; }
      measureDeferredWrap(raw, { start, end: limit }, width, kind, (rows, indent) => {
        const final = limit === end;
        const commit = final ? (rows?.length ?? 0) - 1 : Math.max(1, (rows?.length ?? 0) - 8);
        if (!rows || commit < 0 || commit >= rows.length || breaks.length + commit > 16_384) {
          finish();
          return;
        }
        for (let row = 0; row < commit; row++) breaks.push({ at: rows[row].next, indent });
        if (!final) {
          const resumed = rows[commit - 1].next;
          if (resumed > start) next(resumed);
          else finish();
          return;
        }
        finish(breaks);
      }, index);
    };
    next(first);
  }

  function prepareVisibleLongWrap(text: TextWindow, top: number) {
    const width = input.clientWidth - 4;
    if (!softWrap || detached || width <= 24
      || measuringLongWrapRow !== undefined && longWrapRowIsVisible(measuringLongWrapRow)) return;
    const stop = text.source(text.text.length);
    for (let line = top; line <= text.last && lineTop(line) < verticalViewport.top + viewport.clientHeight; line++) {
      const span = snapshot.line(line);
      if (!span || paragraphAt(line) || wrapRows?.breaks.has(line)) continue;
      if (span.end - span.start <= IMMEDIATE_WRAP_UNITS) continue;
      const context = currentCodeContext(span);
      const content = contentEnd(span);
      const end = context ? span.end : content;
      if (end - span.start > MAX_WRAP_UNITS) {
        if (prepareWindowedLine(line, span)) return;
        continue;
      }
      if (span.start < text.start || span.end > stop) continue;
      if (content - span.start <= IMMEDIATE_WRAP_UNITS) continue;
      const raw = snapshot.read({ start: span.start, end: content });
      if (!raw || (context ? contextualWrapCache.has(line) : longWrapCache.has(raw))) continue;
      if (beginLongWrap(line)) {
        prepareLongWrap(raw, line, { start: span.start, end }, width, softWrap, context);
        return;
      }
    }
  }

  function retainLongWrapAnchor(top: number, inset: number) {
    const previous = wrapRows?.breaks.get(top);
    const span = previous && snapshot.line(top);
    if (previous && span && span.end - span.start > IMMEDIATE_WRAP_UNITS) {
      const part = Math.min(previous.length, Math.floor(Math.max(0, inset) / ROW_HEIGHT));
      const selection = selected();
      const caret = selection.direction === "backward" ? selection.start : selection.end;
      const caretY = snapshot.lineAt(caret) === top ? visualSlice(top, caret, selection.upstream)?.y : undefined;
      const visible = caretY !== undefined && caretY + ROW_HEIGHT > verticalViewport.top
        && caretY < verticalViewport.top + viewport.clientHeight;
      longWrapAnchor = { row: top, offset: previous[part - 1]?.at ?? span.start,
        inset: Math.max(0, inset) % ROW_HEIGHT, caret: visible ? caret : undefined };
    } else if (longWrapAnchor?.row !== top) longWrapAnchor = undefined;
  }

  function resetWrapMetrics(top: number, inset: number, width: number) {
    retainLongWrapAnchor(top, inset);
    if (longWrapAnchor?.row !== top && (wrapRows?.breaks.has(top) || wrapRows?.paragraphs.has(top))) {
      const slice = visualSliceAtY(top, verticalViewport.top);
      if (slice) wrapAnchor = { row: top, inset, source: slice.start };
    }
    wrapWidth = width;
    wrapCache.clear();
    longWrapCache.clear();
    contextualWrapCache.clear();
    windowedWrapCache = undefined;
    attemptedWindowedLines.clear();
    cancelLongWrap();
    wrapRows = softWrap ? new SoftRowIndex(snapshot.lines) : undefined;
  }

  function wrapWindow(text: TextWindow, top: number): { window: TextWindow; scrollTop?: number } {
    const width = input.clientWidth - 4;
    const anchor = wrapAnchor;
    const inset = anchor?.inset ?? verticalViewport.top - lineTop(top);
    wrapAnchor = undefined;
    if (!wrapRows || !softWrap || width <= 24) return { window: text };
    const breaks: SoftBreak[] = [];
    const folds: number[] = [];
    const stop = text.source(text.text.length);
    for (let line = text.first; line <= text.last; line++) {
      const span = snapshot.line(line);
      if (!span || span.start < text.start || span.end > stop) continue;
      const group = paragraphAt(line);
      if (group && (group.first !== line || group.end > stop)) continue;
      const context = currentCodeContext(span);
      const end = group?.end ?? contentEnd(span);
      if (end - span.start > MAX_WRAP_UNITS) continue;
      const installed = !group && wrapRows.breaks.get(line);
      if (installed) { breaks.push(...installed); continue; }
      const raw = snapshot.read({ start: span.start, end });
      if (!raw) continue;
      const endings: number[] = [], starts = [span.start];
      if (group) {
        for (let member = group.first; member < group.last; member++) {
          const row = snapshot.line(member)!;
          const ending = contentEnd(row);
          if (ending === row.end) break;
          endings.push(ending);
          starts.push(row.end);
        }
        if (endings.length !== group.last - group.first) continue;
      }
      const deferred = !group && raw.length > IMMEDIATE_WRAP_UNITS;
      let relative = context ? contextualWrapCache.get(line) : (deferred ? longWrapCache : wrapCache).get(raw);
      if (deferred && !relative) continue;
      if (!relative) {
        const display = group ? raw.replace(/\r?\n/g, " ") : raw;
        const indent = softWrap === "code" ? 2 : 0;
        const indentWidth = indent ? measureRow(" ".repeat(indent))(indent) : 0;
        const advance = measureRow(display);
        const rows = advance(display.length) <= width ? [] : snapshot.wrap(
          { start: span.start, end: context ? span.end : end },
          { width, kind: softWrap, indent: indentWidth, softEndings: endings, indexedCode: context }, source => {
          let previous = 0;
          return Array.from({ length: source.length + 1 }, (_, index) => {
            if (!index || isInsidePair(source, index)) return previous;
            previous = advance(Math.min(index, display.length));
            return previous;
          });
        });
        if (!rows) continue;
        relative = rows.slice(0, -1).map(row => ({ at: row.next - span.start, indent }));
        if (context) cacheContextualWrap(line, relative);
        else {
          if (wrapCache.size >= 512) wrapCache.delete(wrapCache.keys().next().value!);
          wrapCache.set(raw, relative);
        }
      }
      const authored = relative.map(point => ({ at: span.start + point.at, indent: point.indent }));
      breaks.push(...authored);
      if (group) {
        folds.push(...endings);
        wrapRows.addParagraph({ ...group, starts, breaks: authored });
        line = group.last;
      } else wrapRows.add(line, authored);
    }
    const grouped = wrapRows.paragraphs.get(top);
    const end = (grouped?.last ?? top) + 1;
    const rowTop = lineTop(top);
    const sourceY = anchor?.source === undefined ? undefined : visualSlice(top, anchor.source)?.y;
    const anchored = sourceY === undefined
      ? rowTop + Math.min(Math.max(0, inset), Math.max(0, layoutTop(end) - rowTop - 1))
      : sourceY + Math.max(0, inset) % ROW_HEIGHT;
    const window = text.projected(snapshot, breaks, folds);
    const firstVisible = paragraphAt(top)?.first ?? top;
    const mountedEnd = window.source(window.text.length);
    if (text.first < firstVisible && mountedEnd < stop) {
      const bottomY = anchored + Math.max(0, viewport.clientHeight - 1);
      const bottom = logicalAt(bottomY);
      const visibleEnd = visualSliceAtY(bottom, bottomY)?.end ?? mountedEnd;
      if (mountedEnd < visibleEnd) {
        const count = Math.max(bottom - firstVisible + 1, Math.ceil(viewport.clientHeight / ROW_HEIGHT)) + OVERSCAN;
        wrapAnchor = { row: top, inset: anchored - rowTop, source: visualSliceAtY(top, anchored)?.start };
        return wrapWindow(windowAt(snapshot, firstVisible, count), top);
      }
    }
    return { window, scrollTop: anchored };
  }

  function setSoftWrap(next?: SoftWrap) {
    requestedSoftWrap = next;
    if (softWrap === next || composing) return;
    const top = logicalAt(verticalViewport.top);
    const selection = selected();
    softWrap = next;
    pending = undefined;
    wrapAnchor = undefined;
    longWrapAnchor = undefined;
    wrapRows = next ? new SoftRowIndex(snapshot.lines) : undefined;
    wrapCache.clear();
    longWrapCache.clear();
    windowedWrapCache = undefined;
    attemptedWindowedLines.clear();
    cancelLongWrap();
    releaseCodeContext();
    updateScrollHeight();
    verticalViewport.top = lineTop(top);
    install(selection, true);
  }

  function selected(): Selection {
    return parked ?? sourceSelection(input.selectionStart, input.selectionEnd, input.selectionDirection);
  }

  function sourceSelection(start: number, end: number, direction: Selection["direction"]): Selection {
    const seam = start === end ? window.seam(start) : undefined;
    return {
      start: window.source(start),
      end: window.source(end),
      direction,
      upstream: seam && seam.offset > 0 && seam.start === start ? true : undefined,
    };
  }

  function install(selection: Selection, force = false, revealHorizontal = false) {
    const top = wrapAnchor?.row ?? logicalAt(verticalViewport.top);
    if (softWrap && input.clientWidth - 4 !== wrapWidth) {
      wrapAnchor ??= { row: top, inset: verticalViewport.top - lineTop(top) };
      resetWrapMetrics(top, wrapAnchor.inset, input.clientWidth - 4);
    }
    const visible = Math.ceil(viewport.clientHeight / ROW_HEIGHT);
    requestCodeWindow(top, visible);
    const caret = selection.direction === "backward" ? selection.start : selection.end;
    const row = snapshot.lineAt(caret);
    const visibleCaret = row !== undefined && row >= top && lineTop(row) < verticalViewport.top + viewport.clientHeight ? row : undefined;
    const bottom = logicalAt(verticalViewport.top + Math.max(0, viewport.clientHeight - 1));
    const wrappedRow = softWrap ? firstWindowedLine(top, bottom) : undefined;
    if (wrappedRow !== undefined) {
      wrapAnchor = undefined;
      clearHorizontal();
      installVerticalSlice(selection, wrappedRow, top, visible, force, revealHorizontal && row === wrappedRow);
      prepareVisibleLongWrap(window, logicalAt(verticalViewport.top));
      return;
    }
    const hadVerticalSlice = verticalSlice !== undefined;
    verticalSlice = undefined;
    force ||= hadVerticalSlice;
    const activeRow = (revealHorizontal || hadVerticalSlice) && visibleCaret !== undefined ? visibleCaret
      : horizontal && horizontal.row >= top && horizontal.row < top + visible ? horizontal.row
      : firstOversizedLine(visibleCaret === window.first ? visibleCaret : top,
        Math.min(top + visible, logicalAt(verticalViewport.top + Math.max(0, viewport.clientHeight - 1)) + 1));
    const activeLine = activeRow === undefined ? undefined : snapshot.line(activeRow);
    if (activeRow !== undefined && activeLine && activeLine.end - activeLine.start > MAX_WINDOW_UNITS) {
      wrapAnchor = undefined;
      const reading = hadVerticalSlice && longWrapAnchor?.row === activeRow && longWrapAnchor.caret === undefined
        ? longWrapAnchor.offset : undefined;
      const shown = reading === undefined ? selection : { start: reading, end: reading, direction: "none" as const };
      installHorizontal(shown, activeRow, activeLine, top, visible, force,
        reading !== undefined || (revealHorizontal || hadVerticalSlice) && row === activeRow);
      if (reading !== undefined) setWindowSelection(selection);
      if (longWrapAnchor && longWrapAnchor.fallbackTop === undefined) longWrapAnchor.fallbackTop = verticalViewport.top;
      prepareWindowedLine(activeRow, activeLine);
      return;
    }
    if (horizontal) { clearHorizontal(); force = true; }
    let first = Math.max(0, top - OVERSCAN);
    let last = Math.min(snapshot.lines - 1, first + visible + 2 * OVERSCAN);
    first = paragraphAt(first)?.first ?? first;
    last = paragraphAt(last)?.last ?? last;
    if (!force && (window.first === 0 || top > window.first + 4)
      && (window.last === snapshot.lines - 1 || top + visible + 4 <= window.last)) {
      prepareVisibleLongWrap(window, top);
      return;
    }
    const previous = window;
    const pinnedRight = previous.start > (snapshot.line(previous.first)?.start ?? previous.start)
      && input.scrollLeft + input.clientWidth >= input.scrollWidth - 2;
    const focus = row !== undefined && row >= top && row <= top + visible ? { row, offset: caret } : undefined;
    const next = windowAt(snapshot, first, last - first + 1, paragraphAt(top)?.first ?? top, focus, !!softWrap);
    const wrapped = softWrap ? wrapWindow(next, top) : undefined;
    window = wrapped?.window ?? next;
    updateScrollHeight();
    setNativeTop(lineTop(window.first));
    input.style.height = `${Math.max(viewport.clientHeight, layoutTop(window.last + 1) - lineTop(window.first))}px`;
    if (input.value !== window.text) input.value = window.text;
    setWindowSelection(selection);
    if (wrapped?.scrollTop !== undefined && verticalViewport.top !== wrapped.scrollTop) {
      verticalViewport.top = wrapped.scrollTop;
    }
    if (softWrap && revealHorizontal && row !== undefined) {
      const y = visualSlice(row, caret, selection.upstream)?.y ?? lineTop(row);
      if (y < verticalViewport.top) verticalViewport.top = y;
      else if (y + ROW_HEIGHT > verticalViewport.top + viewport.clientHeight) {
        verticalViewport.top = y + ROW_HEIGHT - viewport.clientHeight;
      }
    }
    if (pinnedRight && window.first === previous.first && !parked) input.scrollLeft = input.scrollWidth;
    // The textarea's old visual height can still keep the scrollbar alive
    // until its fallback text and height are installed.
    if (longWrapAnchor && longWrapAnchor.fallbackTop === undefined) longWrapAnchor.fallbackTop = verticalViewport.top;
    prepareVisibleLongWrap(window, logicalAt(verticalViewport.top));
  }

  function clearHorizontal() {
    if (!horizontal) return;
    horizontal = undefined;
    spacer.style.width = "";
    input.style.left = "";
    input.style.width = "";
    input.classList.remove("rust-editor-field--horizontal");
    viewport.scrollLeft = 0;
    input.scrollLeft = 0;
  }

  function firstWindowedLine(top: number, bottom: number) {
    for (let row = top; row <= bottom; row++) {
      if (attemptedWindowedLines.has(row) && wrapRows?.breaks.has(row)) return row;
    }
    return undefined;
  }

  function installVerticalSlice(selection: Selection, row: number, top: number, visible: number, force: boolean, reveal: boolean) {
    const line = snapshot.line(row)!;
    const layout = wrapRows!;
    const breaks = layout.breaks.get(row)!;
    const rowTop = layoutTop(row);
    updateScrollHeight();
    if (reveal) {
      const caret = selection.direction === "backward" ? selection.start : selection.end;
      const y = visualSlice(row, caret, selection.upstream)!.y;
      if (y < verticalViewport.top || y + ROW_HEIGHT > verticalViewport.top + viewport.clientHeight) {
        verticalViewport.top = Math.max(rowTop, y - viewport.clientHeight + ROW_HEIGHT);
      }
    }
    const part = Math.max(0, Math.min(breaks.length, Math.floor((verticalViewport.top - rowTop) / ROW_HEIGHT)));
    const firstPart = Math.max(0, part - OVERSCAN);
    const lastPart = Math.min(breaks.length, part + visible + OVERSCAN);
    if (!force && verticalSlice?.row === row && verticalViewport.top >= verticalSlice.y
      && verticalViewport.top + viewport.clientHeight <= verticalSlice.y + input.clientHeight
      && (verticalSlice.firstPart === 0 || part >= verticalSlice.firstPart + 4)
      && (verticalSlice.lastPart === breaks.length || part + visible + 4 <= verticalSlice.lastPart)) return;
    const first = firstPart > 0 ? row : top;
    const start = breaks[firstPart - 1]?.at ?? snapshot.line(first)!.start;
    const following = Math.min(snapshot.lines - 1, row + visible);
    let end = breaks[lastPart]?.at ?? Math.min(snapshot.line(following)!.end, line.end + 2048);
    if (lastPart === breaks.length) {
      const throughY = verticalViewport.top + (visible + OVERSCAN) * ROW_HEIGHT - 1;
      const through = logicalAt(throughY);
      for (let next = row + 1; next <= through; next++) {
        if (!layout.breaks.has(next) && !layout.paragraphs.has(next)) continue;
        const tail = visualSliceAtY(next, throughY);
        if (tail) end = Math.max(end, tail.end);
      }
    }
    const boundedEnd = Math.min(end, start + MAX_WINDOW_UNITS);
    const y = firstPart > 0 ? rowTop + firstPart * ROW_HEIGHT : lineTop(first);
    const raw = readWindow(snapshot, first, start, boundedEnd);
    const projected: SoftBreak[] = [];
    const folds: number[] = [];
    for (let current = raw.first; current <= raw.last; current++) {
      const paragraph = layout.paragraphs.get(current);
      if (paragraph && paragraph.first !== current) continue;
      const points = paragraph?.breaks ?? layout.breaks.get(current);
      if (points) projected.push(...points.slice(wrappedPart(points, start), wrappedPart(points, boundedEnd - 1)));
      if (paragraph) {
        for (let member = current; member < Math.min(paragraph.last, raw.last); member++) {
          folds.push(contentEnd(snapshot.line(member)!));
        }
        current = paragraph.last;
      }
    }
    window = raw.projected(snapshot, projected, folds, breaks[firstPart - 1]?.indent ?? 0);
    const mountedEnd = window.source(window.text.length);
    verticalSlice = { row, firstPart, lastPart: Math.min(lastPart, wrappedPart(breaks, mountedEnd)), y };
    setNativeTop(y);
    input.style.height = `${Math.max(ROW_HEIGHT, (window.text.split("\n").length) * ROW_HEIGHT)}px`;
    if (input.value !== window.text) input.value = window.text;
    setWindowSelection(selection);
  }

  function firstOversizedLine(start: number, end: number): number | undefined {
    for (let line = start; line < Math.min(end, snapshot.lines); line++) {
      const range = snapshot.line(line);
      if (range && range.end - range.start > MAX_WINDOW_UNITS) return line;
    }
    return undefined;
  }

  function installHorizontal(selection: Selection, row: number, line: Span, top: number, visible: number, force: boolean, reveal: boolean) {
    if (columnWidth === undefined) {
      measure.textContent = "0".repeat(256);
      columnWidth = measure.getBoundingClientRect().width / 256 || 8;
    }
    const width = viewport.clientWidth;
    const end = contentEnd(line);
    const logicalWidth = (end - line.start) * columnWidth + 4;
    const physicalWidth = Math.ceil(Math.min(MAX_SCROLL_WIDTH, Math.max(width, logicalWidth)));
    const scale = Math.max(1, (logicalWidth - width) / Math.max(1, physicalWidth - width));
    const sameRow = horizontal?.row === row;
    const previousX = sameRow ? viewport.scrollLeft * (horizontal?.scale ?? scale) : 0;
    spacer.style.width = `${physicalWidth}px`;
    updateScrollHeight();
    input.classList.add("rust-editor-field--horizontal");
    if (!sameRow || reveal) {
      let x = previousX;
      if (reveal) {
        const caret = selection.direction === "backward" ? selection.start : selection.end;
        const newX = Math.max(0, Math.min(end, caret) - line.start) * columnWidth;
        x = Math.min(x, newX);
        x = Math.max(x, newX - width + 4);
      }
      viewport.scrollLeft = Math.max(0, Math.min(physicalWidth - width, x / scale));
    }
    const position = viewport.scrollLeft;
    const x = position * scale;
    const column = Math.min(end - line.start, Math.floor(x / columnWidth));
    const keepLeadingRows = !softWrap && row > top && x < width;
    const local = line.start + column - window.start;
    const visibleUnits = Math.ceil(width / columnWidth);
    const leadingSafe = local > 256 || window.start === line.start;
    const trailingSafe = local + visibleUnits + 256 < window.text.length || window.source(window.text.length) >= end;
    if (force || !sameRow || window.first !== (keepLeadingRows ? top : row)
      || local < 0 || local > window.text.length || !leadingSafe || !trailingSafe) {
      if (keepLeadingRows) window = windowAt(snapshot, top, visible + OVERSCAN);
      else {
        const start = line.start + Math.max(0, Math.min(column - (HORIZONTAL_WINDOW_UNITS >>> 1), end - line.start - HORIZONTAL_WINDOW_UNITS));
        const boundary = snapshot.lineAt(start) === undefined ? start + 1 : start;
        window = readWindow(snapshot, row, boundary, Math.min(line.end, boundary + HORIZONTAL_WINDOW_UNITS));
      }
      if (input.value !== window.text) input.value = window.text;
      setWindowSelection(selection);
    }
    input.style.left = `${position}px`;
    setNativeTop(lineTop(window.first));
    input.style.width = `${width}px`;
    input.style.height = `${viewport.clientHeight}px`;
    const startX = Math.max(0, window.start - line.start) * columnWidth;
    input.scrollLeft = Math.max(0, x - startX);
    horizontal = { row, scale, startX, position, nativeLeft: input.scrollLeft };
  }

  function nativeHorizontalScroll() {
    if (detached || !horizontal || composing || Math.abs(input.scrollLeft - horizontal.nativeLeft) < 1) return;
    if (parked) {
      input.scrollLeft = horizontal.nativeLeft;
      return;
    }
    viewport.scrollLeft = (horizontal.startX + input.scrollLeft) / horizontal.scale;
  }

  function setWindowSelection(selection: Selection) {
    if (selectionGroup && !sameGroupPrimary(selectionGroup, selection)) clearSelectionGroup();
    const collapsed = selection.start === selection.end;
    const upstream = collapsed && selection.upstream && selection.start > window.start;
    const start = window.local(selection.start, upstream);
    const end = collapsed ? start : window.local(selection.end, true);
    parked = start === undefined || end === undefined ? selection : undefined;
    const clip = (offset: number) => offset <= window.start ? 0
      : offset >= window.source(window.text.length) ? window.text.length : window.local(offset - 1) ?? 0;
    input.setSelectionRange(start ?? clip(selection.start), end ?? clip(selection.end), selection.direction);
    scheduleCarets();
  }

  function scheduleCarets() {
    if (detached || (!selectionGroup && !presence && !buffer.publishCaret) || caretFrame !== undefined) return;
    caretFrame = requestAnimationFrame(() => {
      caretFrame = undefined;
      if (hasCaret && !composing) {
        const selection = selected();
        buffer.publishCaret?.(snapshot, selection.direction === "backward" ? selection.start : selection.end);
      }
      paintCarets();
      paintSelectionGroup();
    });
  }

  function paintSelectionGroup() {
    if (input.value !== window.text) return;
    const group = activeSelectionGroup();
    if (!group) return;
    const marks = document.createDocumentFragment();
    const top = verticalViewport.top;
    const bottom = top + viewport.clientHeight;
    for (const [index, range] of group.ranges.entries()) {
      if (index === group.primary) continue;
      const row = snapshot.lineAt(range.start);
      if (row === undefined) continue;
      const first = visualSlice(row, range.start);
      if (!first || first.y >= bottom) continue;
      if (range.start === range.end) {
        paint(range);
        continue;
      }
      for (let y = Math.max(first.y, top); y < bottom;) {
        const part = visualSliceAtY(logicalAt(y), y);
        if (!part || part.start >= range.end) break;
        const start = Math.max(part.start, range.start), end = Math.min(part.end, range.end);
        if (start < end) paint({ start, end });
        y = Math.max(y + 1, part.y + ROW_HEIGHT);
      }
    }
    groupMarks.replaceChildren(marks);

    function paint(range: Span) {
      const rect = sourceInlineRect(range);
      if (!rect) return;
      const marker = document.createElement("span");
      marker.className = "rust-editor-secondary-selection";
      marker.dataset.kind = range.start === range.end ? "caret" : "range";
      marker.style.width = `${Math.max(2, rect.width)}px`;
      marker.style.transform = `translate(${rect.x + viewport.scrollLeft}px, ${rect.y + viewport.scrollTop}px)`;
      marks.append(marker);
    }
  }

  function paintCarets() {
    if (!presence) return;
    const visible = new Set<number>();
    const top = verticalViewport.top;
    const bottom = top + viewport.clientHeight;
    for (const { client, offset } of buffer.remoteCarets?.() ?? []) {
      const row = snapshot.lineAt(offset);
      const part = row === undefined ? undefined : visualSlice(row, offset);
      if (!part || part.y + ROW_HEIGHT <= top || part.y >= bottom) continue;
      const start = nativePartStart(Math.max(part.start, window.start), part.continuation);
      const end = window.local(offset);
      if (start === undefined || end === undefined) continue;
      const next = window.text.indexOf("\n", start);
      const text = window.text.slice(start, next < 0 ? undefined : next);
      const node = document.createTextNode(text || "\u200b");
      measure.replaceChildren(node);
      const hit = document.createRange();
      hit.setStart(node, Math.min(end - start, node.length));
      hit.collapse(true);
      const x = hit.getBoundingClientRect().left - measure.getBoundingClientRect().left + 2 - input.scrollLeft;
      if (x < 0 || x >= viewport.clientWidth) continue;
      visible.add(client);
      let marker = markers.get(client);
      if (!marker) {
        marker = document.createElement("span");
        marker.className = "rust-editor-peer-caret";
        marker.style.backgroundColor = `hsl(${client % 360} 85% 48%)`;
        presence.append(marker);
        markers.set(client, marker);
      }
      marker.dataset.offset = String(offset);
      marker.style.transform = `translate(${x + (horizontal?.position ?? 0)}px, ${nativeY(part.y)}px)`;
    }
    for (const [client, marker] of markers) {
      if (visible.has(client)) continue;
      marker.remove();
      markers.delete(client);
    }
  }

  const activateCaret = () => { hasCaret = true; scheduleCarets(); };
  const releaseCarets = buffer.observeCarets?.(scheduleCarets);

  function scroll() {
    if (detached) return;
    rebaseNativeTop();
    interaction++;
    if (!composing) install(selected());
    else if (horizontal && viewport.scrollLeft !== horizontal.position) viewport.scrollLeft = horizontal.position;
    if (drag?.anchor !== undefined) scheduleDrag();
    scheduleCarets();
  }

  function resize() {
    if (detached || composing) return;
    const width = fontProbe.getBoundingClientRect().width;
    if (width !== fontProbeWidth) {
      fontProbeWidth = width;
      columnWidth = undefined;
      sliceAdvances.clear();
      if (softWrap) {
        const row = logicalAt(verticalViewport.top);
        wrapAnchor = { row, inset: verticalViewport.top - lineTop(row) };
        resetWrapMetrics(row, wrapAnchor.inset, input.clientWidth - 4);
      }
    }
    install(selected(), true);
  }

  function pointer(event: PointerEvent) {
    clearSelectionGroup();
    historyRun = undefined;
    interaction++;
    parked = undefined;
    verticalGoal = undefined;
    if (!composing && event.pointerType === "mouse" && event.button === 0
      && !event.shiftKey && !event.metaKey && !event.ctrlKey && !event.altKey) {
      drag = { id: event.pointerId, x: event.clientX, y: event.clientY };
    }
  }

  function dragMove(event: PointerEvent) {
    if (!drag || drag.id !== event.pointerId || !(event.buttons & 1)) return;
    drag.x = event.clientX;
    drag.y = event.clientY;
    if (drag.anchor === undefined) {
      const top = viewport.getBoundingClientRect().top;
      if (drag.y >= top && drag.y < top + viewport.clientHeight) return;
      const native = selected();
      drag.anchor = native.direction === "backward" ? native.end : native.start;
      input.setPointerCapture(event.pointerId);
    }
    event.preventDefault();
    scheduleDrag();
  }

  function suppressNativeDrag(event: MouseEvent) {
    if (drag?.anchor !== undefined) event.preventDefault();
  }

  function dragStop(event: PointerEvent) {
    if (!drag || drag.id !== event.pointerId) return;
    if (drag.anchor !== undefined && event.type === "pointerup") {
      placeDrag(drag, viewport.getBoundingClientRect().top);
      event.preventDefault();
    }
    cancelDrag();
  }

  function cancelDrag() {
    const id = drag?.id;
    drag = undefined;
    if (dragFrame !== undefined) cancelAnimationFrame(dragFrame);
    dragFrame = undefined;
    if (id !== undefined && input.hasPointerCapture(id)) input.releasePointerCapture(id);
  }

  function scheduleDrag() {
    if (dragFrame !== undefined) return;
    dragFrame = requestAnimationFrame(() => {
      dragFrame = undefined;
      if (drag?.anchor === undefined) return;
      const top = viewport.getBoundingClientRect().top;
      const before = verticalViewport.top;
      const overflow = drag.y - Math.max(top, Math.min(top + viewport.clientHeight - 1, drag.y));
      if (overflow) verticalViewport.top += Math.sign(overflow) * Math.min(144, ROW_HEIGHT + Math.abs(overflow));
      install(selected());
      placeDrag(drag, top);
      if (verticalViewport.top !== before) scheduleDrag();
    });
  }

  function placeDrag(active: NonNullable<typeof drag>, top: number) {
    const anchor = active.anchor;
    if (anchor === undefined) return;
    const relative = Math.min(viewport.clientHeight - 1, Math.max(0, active.y - top));
    const y = verticalViewport.top + relative;
    const row = Math.min(snapshot.lines - 1, logicalAt(y));
    const focus = hitOffset(row, active.x, y);
    if (focus === undefined) return;
    setWindowSelection({ start: Math.min(anchor, focus), end: Math.max(anchor, focus), direction: focus < anchor ? "backward" : "forward" });
  }

  // Hover reads the same visible row as pointer selection. Coordinates outside
  // the mounted source viewport have no authored position.
  function sourceOffsetAtPoint(clientX: number, clientY: number) {
    if (detached || composing) return;
    const rect = viewport.getBoundingClientRect();
    const x = clientX - rect.left, y = clientY - rect.top;
    if (x < 0 || x >= viewport.clientWidth || y < 0 || y >= viewport.clientHeight) return;
    const logicalY = verticalViewport.top + y;
    return hitOffset(logicalAt(logicalY), clientX, logicalY);
  }

  function hitOffset(row: number, clientX: number, clientY: number): number | undefined {
    const part = visualSliceAtY(row, clientY);
    if (!part) return undefined;
    const start = nativePartStart(Math.max(part.start, window.start), part.continuation);
    const end = window.local(Math.min(part.end, window.source(window.text.length)), true);
    if (start === undefined || end === undefined || start > end) return undefined;
    const text = window.text.slice(start, end);
    const x = clientX - input.getBoundingClientRect().left + input.scrollLeft - parseFloat(view.getComputedStyle(input).paddingLeft);
    return window.source(start + offsetAtX(text, x));
  }

  function measureRow(text: string, surface = measure): (offset: number) => number {
    const node = document.createTextNode(text);
    surface.replaceChildren(node);
    const range = document.createRange();
    const origin = surface.getBoundingClientRect().left;
    return (offset: number) => {
      range.setStart(node, offset);
      range.collapse(true);
      return range.getBoundingClientRect().left - (surface === wrapMeasure ? surface.getBoundingClientRect().left : origin);
    };
  }

  function offsetAtX(text: string, x: number): number {
    if (!text || x <= 0) return 0;
    const position = measureRow(text);
    let low = 0;
    let high = text.length;
    while (low < high) {
      const mid = (low + high) >>> 1;
      if (position(mid) < x) low = mid + 1;
      else high = mid;
    }
    if (low > 0 && x - position(low - 1) <= position(low) - x) low--;
    const needsCluster = low > 0 && low < text.length
      && (text.charCodeAt(low) >= 0x300 || text.charCodeAt(low - 1) >= 0x300);
    const cluster = needsCluster ? graphemes?.segment(text).containing(low) : undefined;
    if (cluster && cluster.index < low) {
      const end = cluster.index + cluster.segment.length;
      low = x - position(cluster.index) <= position(end) - x ? cluster.index : end;
    } else if (isInsidePair(text, low)) low++;
    return low;
  }

  function reveal() {
    if (!parked) return;
    const selection = parked;
    const caret = selection.direction === "backward" ? selection.start : selection.end;
    const line = snapshot.lineAt(caret);
    if (line === undefined) return;
    verticalViewport.top = lineTop(line);
    install(selection, true, true);
  }

  // The native document shortcuts target the whole text. A textarea can
  // handle them itself when it contains the entire source. Otherwise keep
  // the selection anchor in source coordinates and reveal its new end.
  function goToDocumentBoundary(event: KeyboardEvent): boolean {
    if (composing || event.isComposing || event.altKey || event.ctrlKey === event.metaKey) return false;
    const navigator = input.ownerDocument.defaultView?.navigator;
    const apple = /Mac|iPhone|iPad|iPod/.test(navigator?.platform ?? "");
    const startKey = apple ? "ArrowUp" : "Home";
    const endKey = apple ? "ArrowDown" : "End";
    if ((apple ? !event.metaKey : !event.ctrlKey) || (event.key !== startKey && event.key !== endKey)) return false;
    if (!parked && window.start === 0 && window.source(window.text.length) === snapshot.length) return false;
    const toStart = event.key === startKey;
    const edge = toStart ? 0 : snapshot.length;
    const prior = selected();
    let anchor = edge;
    let direction: Selection["direction"] = "none";
    if (event.shiftKey) {
      // On Apple platforms Blink and WebKit grow an existing selection
      // from the requested edge and preserve its direction. Gecko keeps
      // the keyboard anchor when crossing the original caret.
      const extendEdge = apple && !navigator?.userAgent.includes("Firefox/") && prior.start !== prior.end;
      anchor = extendEdge ? (toStart ? prior.end : prior.start) : (prior.direction === "backward" ? prior.end : prior.start);
      direction = extendEdge && prior.direction !== "none" ? prior.direction
        : edge < anchor ? "backward" : edge > anchor ? "forward" : "none";
    }
    verticalGoal = undefined;
    showSelection({ start: Math.min(anchor, edge), end: Math.max(anchor, edge), direction }, true);
    return true;
  }

  function key(event: KeyboardEvent) {
    if (selectionGroup && /^(Arrow|Home$|End$|Page|Escape$|Tab$)/.test(event.key)) clearSelectionGroup();
    if (!geckoHistory && /^(Arrow|Home$|End$|Page|Escape$|Tab$)/.test(event.key)) historyRun = undefined;
    interaction++;
    if (goToDocumentBoundary(event)) {
      event.preventDefault();
      return;
    }
    const extendingVertically = !composing && !event.isComposing && event.shiftKey
      && !event.altKey && !event.metaKey && !event.ctrlKey
      && (event.key === "ArrowUp" || event.key === "ArrowDown");
    if (extendingVertically) {
      if (extendVertically(event.key === "ArrowDown")) event.preventDefault();
      return;
    }
    if (!["Shift", "Control", "Alt", "Meta"].includes(event.key)) verticalGoal = undefined;
    if (!composing && !event.isComposing && !event.altKey && (event.metaKey || event.ctrlKey)) {
      const key = event.key.toLowerCase();
      const backward = key === "z" && !event.shiftKey;
      if (key === "z" || (key === "y" && event.ctrlKey && !event.shiftKey)) {
        event.preventDefault();
        replay(backward);
        return;
      }
      if (key === "a" && !event.shiftKey) {
        event.preventDefault();
        setWindowSelection({ start: 0, end: snapshot.length, direction: "forward" });
        return;
      }
      if (["c", "x", "v"].includes(key)) return; // Clipboard events own these commands.
    }
    if (selectionGroup && !composing && !event.isComposing && !event.altKey && !event.metaKey &&
      !event.ctrlKey && (event.key === "Backspace" || event.key === "Delete")) {
      event.preventDefault();
      editSelectionGroup("", event.key === "Backspace" ? -1 : 1);
      return;
    }
    if (parked && parked.start !== parked.end) {
      if (!composing && !event.isComposing && !event.shiftKey && !event.altKey && !event.metaKey && !event.ctrlKey) {
        if (event.key === "Backspace" || event.key === "Delete") {
          event.preventDefault();
          replaceSelection(parked, "", undefined,
            event.key === "Backspace" ? "deleteContentBackward" : "deleteContentForward");
        } else if (["ArrowLeft", "ArrowRight", "Home", "End"].includes(event.key)) {
          event.preventDefault();
          const offset = event.key === "ArrowLeft" || event.key === "Home" ? parked.start : parked.end;
          showSelection({ start: offset, end: offset, direction: "none" }, true);
        }
      }
      return;
    }
    if (parked) {
      reveal();
      if (parked) { event.preventDefault(); return; }
    }
    if (softWrap && !composing && !event.isComposing && !event.shiftKey
      && !event.altKey && !event.metaKey && !event.ctrlKey && input.selectionStart === input.selectionEnd
      && (event.key === "ArrowLeft" || event.key === "ArrowRight")) {
      const offset = input.selectionStart;
      const seam = window.seam(offset);
      const next = seam && (event.key === "ArrowLeft" ? seam.start : seam.end);
      if (next !== undefined && next !== offset) {
        event.preventDefault();
        input.setSelectionRange(next, next);
        scheduleCarets();
        return;
      }
    }
    if (composing || event.shiftKey || event.altKey || event.metaKey || event.ctrlKey
      || (event.key !== "Home" && event.key !== "End")) return;
    const selection = selected();
    const row = snapshot.lineAt(selection.direction === "backward" ? selection.start : selection.end);
    const line = row === undefined ? undefined : snapshot.line(row);
    if (row === undefined || !line || line.end - line.start <= MAX_WINDOW_UNITS) return;
    const destination = event.key === "End" ? contentEnd(line) : line.start;
    event.preventDefault();
    verticalViewport.top = lineTop(row);
    install({ start: destination, end: destination, direction: "none" }, true, true);
    if (!horizontal) input.scrollLeft = event.key === "End" ? input.scrollWidth : 0;
  }

  function contentEnd(line: Span): number {
    const { start, end } = line;
    if (end === start || snapshot.read({ start: end - 1, end }) !== "\n") return end;
    return end - (end - start > 1 && snapshot.read({ start: end - 2, end }) === "\r\n" ? 2 : 1);
  }

  function sourceRowText(line: Span, end: number): string | undefined {
    if (end - line.start > MAX_WINDOW_UNITS) return undefined;
    return snapshot.read({ start: line.start, end })?.replace(/\r/g, "\u240d");
  }

  function extendVertically(down: boolean): boolean {
    const selection = selected();
    const backward = selection.direction === "backward";
    const focus = backward ? selection.start : selection.end;
    const anchor = backward ? selection.end : selection.start;
    const row = snapshot.lineAt(focus);
    const line = row === undefined ? undefined : snapshot.line(row);
    if (row === undefined || !line) return false;
    if (wrapRows && !parked) {
      const local = backward ? input.selectionStart : input.selectionEnd;
      const nativeText = window.text.slice(0, local);
      const y = (verticalSlice?.y ?? lineTop(window.first)) + (nativeText.match(/\n/g)?.length ?? 0) * ROW_HEIGHT;
      const targetY = y + (down ? ROW_HEIGHT : -ROW_HEIGHT);
      const targetRow = logicalAt(Math.max(0, targetY));
      if (targetY >= verticalViewport.top && targetY + ROW_HEIGHT <= verticalViewport.top + viewport.clientHeight) {
        return false; // Native textarea already contains those visual lines.
      }
      const x = verticalGoal?.x ?? (() => {
        const start = nativeText.lastIndexOf("\n") + 1;
        return local === start ? 0 : measureRow(window.text.slice(start, local))(local - start);
      })();
      verticalGoal = { x, column: focus - line.start, inSource: true };
      if (targetY < 0 || targetY >= lineTop(snapshot.lines)) {
        const edge = down ? snapshot.length : 0;
        showSelection({ start: Math.min(anchor, edge), end: Math.max(anchor, edge), direction: down ? "forward" : "backward" }, true);
        return true;
      }
      const inset = targetY - lineTop(targetRow);
      verticalViewport.top = down ? targetY + ROW_HEIGHT - viewport.clientHeight : targetY;
      install(selection, true);
      const left = input.getBoundingClientRect().left + 2 - input.scrollLeft;
      const target = hitOffset(targetRow, left + x, lineTop(targetRow) + inset);
      if (target === undefined) return false;
      setWindowSelection({ start: Math.min(anchor, target), end: Math.max(anchor, target),
        direction: target < anchor ? "backward" : "forward" });
      return true;
    }
    if (!verticalGoal) {
      const column = focus - line.start;
      const text = sourceRowText(line, contentEnd(line));
      const x = text === undefined ? undefined : text.length ? measureRow(text)(Math.min(column, text.length)) : 0;
      verticalGoal = { column, x, inSource: false };
    }
    const nextRow = row + (down ? 1 : -1);
    const nextLine = nextRow >= 0 && nextRow < snapshot.lines ? snapshot.line(nextRow) : undefined;
    const top = verticalViewport.top;
    const bottom = top + viewport.clientHeight;
    if (nextLine && !parked && !verticalGoal.inSource && lineTop(nextRow) >= top
      && lineTop(nextRow + 1) <= bottom && window.local(nextLine.start) !== undefined
      && window.local(contentEnd(nextLine)) !== undefined) return false;

    verticalGoal.inSource = true;
    let target = down ? snapshot.length : 0;
    if (nextLine) {
      const end = contentEnd(nextLine);
      const text = verticalGoal.x === undefined ? undefined : sourceRowText(nextLine, end);
      target = text === undefined ? Math.min(end, nextLine.start + verticalGoal.column)
        : nextLine.start + offsetAtX(text, verticalGoal.x!);
      // The source-column fallback must still land on a scalar boundary.
      if (snapshot.lineAt(target) === undefined) target--;
    }
    const targetRow = nextLine ? nextRow : down ? snapshot.lines - 1 : 0;
    if (lineTop(targetRow) < top) verticalViewport.top = lineTop(targetRow);
    else if (lineTop(targetRow + 1) > bottom) verticalViewport.top = lineTop(targetRow + 1) - viewport.clientHeight;
    install({ start: Math.min(anchor, target), end: Math.max(anchor, target), direction: target < anchor ? "backward" : "forward" }, true, true);
    return true;
  }

  function beginNativeMove() {
    endNativeMove();
    if (composing || parked) return;
    const before = selected();
    if (before.start === before.end) return;
    const text = snapshot.read(before);
    if (text) nativeMove = { base: snapshot, before, text, landed: false };
  }

  function landNativeMove(event: DragEvent) {
    if (!nativeMove) return;
    nativeMove.landed = true;
    if (input.readOnly || composing || nativeMove.base !== snapshot) {
      nativeMove.refused = true;
      event.preventDefault();
    }
  }

  function endNativeMove() {
    const move = nativeMove;
    nativeMove = undefined;
    if (move?.deletion && input.value !== window.text) {
      install(move.base === snapshot ? move.before : selected(), true);
    }
  }

  function stageNativeMove(event: InputEvent): boolean {
    const move = nativeMove;
    if (!move?.landed || (event.inputType !== "deleteByDrag" && event.inputType !== "insertFromDrop")) return false;
    // A copy drop never stages a deletion and follows the ordinary browser path.
    if (!move.refused && event.inputType === "insertFromDrop" && !move.deletion) return false;
    pending = undefined;
    if (!move.refused && move.base === snapshot && !input.readOnly && !composing) {
      const range = { start: input.selectionStart, end: input.selectionEnd };
      if (event.inputType === "deleteByDrag" && input.value === window.text
        && window.source(range.start) === move.before.start && window.source(range.end) === move.before.end) {
        const value = window.text.slice(0, range.start) + window.text.slice(range.end);
        move.deletion = { window, range, value };
        return true;
      }
      if (event.inputType === "insertFromDrop" && move.deletion?.window === window
        && move.deletion.value === input.value && range.start === range.end) {
        move.insertion = range.start;
        return true;
      }
    }
    move.refused = true;
    event.preventDefault();
    return true;
  }

  function observeNativeMove(kind?: string): boolean {
    const move = nativeMove;
    if (!move?.landed || (kind !== "deleteByDrag" && kind !== "insertFromDrop")) return false;
    const deletion = move.deletion;
    if (!move.refused && kind === "insertFromDrop" && !deletion) return false;
    if (kind === "deleteByDrag" && deletion && !move.refused && input.value === deletion.value) return true;
    const at = move.insertion;
    const length = deletion ? input.value.length - deletion.value.length : 0;
    if (!move.refused && deletion && at !== undefined && move.base === snapshot && deletion.window === window
      && length > 0 && input.value.slice(0, at) === deletion.value.slice(0, at)
      && input.value.slice(at + length) === deletion.value.slice(at)) {
      // The browser computed its insertion caret after changing the textarea.
      // Translate it through the original window and move the authored bytes.
      const destination = window.source(at + (at >= deletion.range.start ? deletion.range.end - deletion.range.start : 0));
      const { before, text } = move;
      if (destination < before.start || destination > before.end) {
        const first = destination < before.start ? destination : destination - text.length;
        const last = first + text.length;
        const after = { start: input.selectionStart === at ? first : last,
          end: input.selectionEnd === at ? first : last, direction: input.selectionDirection };
        const changes = [{ at: before.start, removed: text, inserted: "" },
          { at: destination, removed: "", inserted: text }].sort((a, b) => a.at - b.at);
        nativeMove = undefined;
        commit({ changes, before, after }, true);
        return true;
      }
    }
    move.refused = true;
    if (input.value !== window.text) install(move.base === snapshot ? move.before : selected(), true);
    return true;
  }

  function beforeInput(event: InputEvent) {
    // WebKit can delete its selected draft before dispatching compositionstart.
    // Retain the original window range before that native deletion happens.
    if (event.isComposing) compositionStart();
    if (composing) return;
    if (stageNativeMove(event)) return;
    if (!composing && (event.inputType === "historyUndo" || event.inputType === "historyRedo")) {
      if (event.cancelable) {
        event.preventDefault();
        replay(event.inputType === "historyUndo");
      } else {
        pending = { ...selected(), kind: event.inputType };
      }
      return;
    }
    if (selectionGroup) {
      const kind = event.inputType;
      const typing = kind === "insertText" || kind === "insertLineBreak" || kind === "insertParagraph";
      const deleting = kind === "deleteContentBackward" || kind === "deleteContentForward";
      if (event.cancelable && (deleting || typing && (kind !== "insertText" || event.data !== null))) {
        event.preventDefault();
        pending = undefined;
        editSelectionGroup(deleting ? "" : kind === "insertText" ? event.data! : "\n",
          deleting ? kind === "deleteContentBackward" ? -1 : 1 : undefined);
        return;
      }
      if (!typing && !deleting) clearSelectionGroup();
    }
    if (parked && parked.start !== parked.end) {
      pending = undefined;
      if (!event.cancelable || composing || event.isComposing) return;
      event.preventDefault();
      replaceOutsideWindow(parked, event);
      return;
    }
    const wasParked = parked !== undefined;
    reveal();
    if (composing) return;
    if (event.cancelable && !event.isComposing && !input.readOnly
      && event.inputType === "insertText" && event.data !== null
      && input.value.length - (input.selectionEnd - input.selectionStart) + event.data.length > MAX_WINDOW_UNITS) {
      event.preventDefault();
      pending = undefined;
      replaceSelection(selected(), window.replacement(event.data.replace(/\r\n?/g, "\n")), undefined, event.inputType);
      return;
    }
    if (event.cancelable && !event.isComposing && !input.readOnly
      && input.selectionStart === input.selectionEnd
      && (event.inputType === "deleteContentBackward" || event.inputType === "deleteContentForward")) {
      const local = input.selectionStart;
      const seam = window.seam(local);
      const backward = event.inputType === "deleteContentBackward";
      if (seam && (backward ? local > seam.start : local < seam.end)) {
        const at = window.source(local);
        const row = snapshot.lineAt(at);
        let line = row === undefined ? undefined : snapshot.line(row);
        if (backward && row !== undefined && row > 0 && line?.start === at) line = snapshot.line(row - 1);
        const text = line && snapshot.read(line);
        if (line && text) {
          const offset = at - line.start;
          const neighbor = offset - Number(backward);
          const cluster = graphemes?.segment(text).containing(neighbor);
          const pairedEnding = text[neighbor] === "\n" && text[neighbor - 1] === "\r";
          const start = cluster?.index ?? (pairedEnding || isInsidePair(text, neighbor) ? neighbor - 1 : neighbor);
          const end = cluster ? start + cluster.segment.length : neighbor + (isInsidePair(text, neighbor + 1) ? 2 : 1);
          const range = { start: line.start + start, end: line.start + end };
          const removed = start >= 0 && end <= text.length ? snapshot.read(range) : undefined;
          if (removed) {
            event.preventDefault();
            pending = undefined;
            commitInput({ at: range.start, removed, inserted: "" }, selected(),
              { start: range.start, end: range.start, direction: "none" }, true, event.inputType);
            return;
          }
        }
      }
    }
    pending = { start: input.selectionStart, end: input.selectionEnd, direction: input.selectionDirection, kind: event.inputType };
    if (wasParked && !parked && !input.readOnly && event.cancelable
      && event.inputType === "insertText" && event.data !== null) {
      // WebKit can discard the native insertion when revealing replaces the field value.
      event.preventDefault();
      input.setRangeText(event.data, pending.start, pending.end, "end");
      update();
    }
  }

  function update(event?: Event) {
    if (composing) return;
    const prior = pending;
    pending = undefined;
    const change = event instanceof InputEvent ? event : undefined;
    const kind = change?.inputType;
    if (observeNativeMove(kind)) return;
    if (kind === "historyUndo" || kind === "historyRedo") {
      replay(kind === "historyUndo", prior?.kind === kind ? prior : undefined);
      return;
    }
    if (window.text === input.value) return;
    if (applyObservedGroupInput(kind ?? prior?.kind)) return;
    clearSelectionGroup();
    if (parked) {
      // Some insertions only report the observed input, with no cancelable beforeinput.
      if (parked.start === parked.end || !change || change.isComposing || !replaceOutsideWindow(parked, change)) {
        install(parked, true);
      }
      return;
    }
    const selectionStart = input.selectionStart;
    const selectionEnd = input.selectionEnd;
    const direction = input.selectionDirection;
    let targeted: Span | undefined = compositionSelection?.local ?? prior;
    if (!compositionSelection && prior && prior.start === prior.end && prior.kind.startsWith("delete")) {
      const removed = window.text.length - input.value.length;
      targeted = prior.kind.endsWith("Backward")
        ? { start: Math.max(0, prior.start - removed), end: prior.end }
        : { start: prior.start, end: prior.end + removed };
    }
    const edit = changedSpan(window.text, input.value, targeted);
    const source = { start: window.source(edit.old.start), end: window.source(edit.old.end) };
    const replacement = window.replacement(edit.text);
    const before = compositionSelection?.source ?? (prior
      ? sourceSelection(prior.start, prior.end, prior.direction)
      : { ...source, direction: "none" as const });
    const removed = snapshot.read(source);
    if (removed === undefined) {
      install(before, true);
      return;
    }
    if (softWrap && !removed && !replacement) {
      install(before, true);
      return;
    }

    const map = (offset: number): number => {
      if (offset <= edit.old.start) return window.source(offset);
      const end = edit.old.start + edit.text.length;
      if (offset < end) return source.start + window.replacement(edit.text.slice(0, offset - edit.old.start)).length;
      return window.source(edit.old.end + offset - end) + replacement.length - (source.end - source.start);
    };
    const selection = { start: map(selectionStart), end: map(selectionEnd), direction };
    commitInput({ at: source.start, removed, inserted: replacement }, before, selection, false,
      compositionSelection ? undefined : kind ?? prior?.kind);
  }

  function replacementRanges(changes: readonly SourceChange[], backward: boolean) {
    let delta = 0;
    return changes.map(({ at, removed, inserted }) => {
      const start = at + (backward ? delta : 0);
      delta += inserted.length - removed.length;
      const expected = backward ? inserted : removed;
      return { start, end: start + expected.length, expected, text: backward ? removed : inserted };
    });
  }

  function applyReplacements(edits: readonly SourceReplacement[], joining = false) {
    if (joining && buffer.localHistory?.replaceJoining && edits.length === 1)
      return buffer.localHistory.replaceJoining(snapshot, edits[0], edits[0].text);
    return edits.length === 1 ? buffer.replace(snapshot, edits[0], edits[0].text)
      : buffer.replaceMany?.(snapshot, edits) === true;
  }

  function mergedHistory(edit: SourceEdit, kind?: string): SourceEdit | undefined {
    const run = historyRun;
    const prior = run?.edit;
    if (!run || !prior || prior.changes.length !== 1 || edit.changes.length !== 1
      || prior.after.start !== edit.before.start || prior.after.end !== edit.before.end
      || edit.before.start !== edit.before.end) return;
    const a = prior.changes[0], b = edit.changes[0];
    const typing = kind === "insertText" || kind === "insertLineBreak";
    const wasTyping = run.kind === "insertText" || run.kind === "insertLineBreak";
    let change: SourceChange | undefined;
    if (typing && wasTyping && !b.removed && b.at === a.at + a.inserted.length) {
      change = { ...a, inserted: a.inserted + b.inserted };
    } else if (webkitHistory && wasTyping && kind === "deleteContentBackward" && !b.inserted
      && b.at >= a.at && b.at + b.removed.length === a.at + a.inserted.length && a.inserted.endsWith(b.removed)) {
      change = { ...a, inserted: a.inserted.slice(0, a.inserted.length - b.removed.length) };
    } else if ((kind === run.kind || webkitHistory && kind?.startsWith("deleteContent")
      && run.kind.startsWith("deleteContent")) && !a.inserted && !b.inserted) {
      if ((kind === "deleteContentBackward" || geckoHistory && kind === "deleteWordBackward")
        && b.at + b.removed.length === a.at)
        change = { at: b.at, removed: b.removed + a.removed, inserted: "" };
      else if ((kind === "deleteContentForward" || geckoHistory && kind === "deleteWordForward") && b.at === a.at)
        change = { ...a, removed: a.removed + b.removed };
    }
    return change ? { changes: [change], before: prior.before, after: edit.after } : undefined;
  }

  function commit(edit: SourceEdit, revealCaret = false, kind?: string) {
    interaction++;
    verticalGoal = undefined;
    const replacements = replacementRanges(edit.changes, false);
    const provisional = visibleParagraphsAfterEdit(replacements);
    if (buffer.localHistory && !buffer.localHistory.replaceJoining) kind = undefined;
    const merged = mergedHistory(edit, kind);
    const joining = !!merged && (!!buffer.localHistory || undo.at(-1) === historyRun?.edit);
    const afterBreak = !geckoHistory && !webkitHistory && historyRun?.kind === "insertLineBreak" && kind === "insertText";
    if (input.readOnly || !applyReplacements(replacements, joining)) {
      historyRun = undefined;
      install(edit.before, true);
      return false;
    }
    const recorded = joining ? merged! : edit;
    const deleted = recorded.changes.length === 1 ? recorded.changes[0] : undefined;
    if (webkitHistory && kind?.startsWith("delete") && deleted && !deleted.inserted && deleted.removed) {
      recorded.before = { start: deleted.at, end: deleted.at + deleted.removed.length,
        direction: kind.endsWith("Backward") ? "backward" : "forward" };
    }
    // Yrs owns source history. Keep only its selections here, and retire
    // those absolute coordinates whenever a remote revision arrives.
    const entry = buffer.localHistory ? { ...recorded, changes: [] } : recorded;
    if (joining) undo[undo.length - 1] = entry;
    else undo.push(entry);
    if (undo.length > 256) undo.shift();
    redo.length = 0;
    historyRun = kind && !afterBreak ? { edit: recorded,
      kind: webkitHistory && joining && recorded.changes[0]?.inserted ? "insertText" : kind } : undefined;
    snapshot.close();
    snapshot = buffer.snapshot();
    renewWrapIndex(provisional);
    restoreSelectionGroup(edit.groupAfter);
    const target = edit.groupAfter ? normalizeCrlfSelection(edit.after) : edit.after;
    showSelection(selectionGroup?.ranges[selectionGroup.primary] ?? target, revealCaret);
    publishHistory();
    return true;
  }

  function replaceSelection(before: Selection, inserted: string, removed?: string, kind?: string) {
    if (input.readOnly) { install(before, true); return; }
    const original = removed ?? snapshot.read(before);
    if (original === undefined) { install(before, true); return; }
    if (!original && !inserted) return;
    const end = before.start + inserted.length;
    commitInput({ at: before.start, removed: original, inserted }, before, { start: end, end, direction: "none" }, true, kind);
  }

  let sourceInput: SourceInput | undefined;
  let inputPlanner: InputPlanner | undefined;
  function setSourceInput(handler?: SourceInput) { sourceInput = handler; }
  function setInputPlanner(handler?: InputPlanner) { inputPlanner = handler; }

  function commitInput(change: SourceChange, before: Selection, after: Selection, reveal: boolean, kind?: string) {
    const plan = inputPlanner?.(change, before, after, kind);
    if (plan?.change === null) {
      historyRun = undefined;
      interaction++;
      showSelection(plan.selection, true);
      scheduleCarets();
      plan.applied?.([]);
      return;
    }
    const proposed = plan?.change ?? change, target = plan?.selection ?? after;
    const prepared = sourceInput?.(proposed, target);
    if (prepared === false) { install(before, true); return; }
    if (!prepared) {
      const changes = [proposed];
      if (commit({ changes, before, after: target }, reveal, plan?.isolate ? undefined : kind)) plan?.applied?.(changes);
      return;
    }
    const selection = { ...prepared.selection, direction: target.direction };
    if (commit({ changes: prepared.changes, before, after: selection, onReplay: prepared.onReplay }, reveal)) {
      prepared.applied();
      plan?.applied?.(prepared.changes);
    }
  }

  function replaceOutsideWindow(selection: Selection, event: InputEvent): boolean {
    const kind = event.inputType;
    if (kind.startsWith("delete")) replaceSelection(selection, "", undefined, kind);
    else if ((kind === "insertText" || kind === "insertReplacementText" || kind === "insertCompositionText"
      || kind === "insertFromComposition") && event.data !== null) {
      replaceSelection(selection, window.replacement(event.data), undefined, kind);
    } else if (kind === "insertLineBreak" || kind === "insertParagraph") {
      replaceSelection(selection, window.replacement("\n"), undefined, kind);
    } else return false;
    return true;
  }

  function copyOrCut(event: ClipboardEvent) {
    const before = selected();
    const cutting = event.type === "cut";
    if (!event.clipboardData || before.start === before.end) return;
    event.preventDefault();
    if (cutting && (input.readOnly || composing)) return;
    const text = snapshot.read(before);
    if (text === undefined) return;
    event.clipboardData.setData("text/plain", text);
    if (cutting) replaceSelection(before, "", text);
  }

  function paste(event: ClipboardEvent) {
    if (!event.clipboardData || !event.clipboardData.types.includes("text/plain")) return;
    event.preventDefault();
    if (input.readOnly || composing) return;
    const text = event.clipboardData.getData("text/plain");
    if (!text) return;
    if (selectionGroup) editSelectionGroup(text);
    else replaceSelection(selected(), text);
  }

  function replay(backward: boolean, fallback = selected()) {
    historyRun = undefined;
    pending = undefined;
    if (detached || composing || input.readOnly) { install(fallback, true); return false; }
    if (buffer.localHistory) {
      const changes = buffer.localHistory.replay(backward);
      if (!changes) { install(fallback, true); return false; }
      interaction++;
      const start = changes.reduce((at, edit) => offsetAfterEdit(at, edit, true), fallback.start);
      const end = fallback.start === fallback.end ? start
        : changes.reduce((at, edit) => offsetAfterEdit(at, edit, false), fallback.end);
      snapshot.close();
      snapshot = buffer.snapshot();
      renewWrapIndex();
      const from = backward ? undo : redo;
      const to = backward ? redo : undo;
      const metadata = from.pop();
      if (metadata) to.push(metadata);
      const selection = metadata ? backward ? metadata.before : metadata.after
        : { start: Math.min(start, end), end: Math.max(start, end), direction: fallback.direction };
      showSelection(selection, true);
      publishHistory();
      metadata?.onReplay?.(backward);
      return true;
    }
    const from = backward ? undo : redo;
    const to = backward ? redo : undo;
    const edit = from.at(-1);
    if (!edit) { install(fallback, true); return false; }
    interaction++;
    const replacements = replacementRanges(edit.changes, backward);
    if (replacements.some(range => snapshot.read(range) !== range.expected)) {
      undo.length = redo.length = 0;
      install(fallback, true);
      publishHistory();
      return false;
    }
    const provisional = visibleParagraphsAfterEdit(replacements);
    if (!applyReplacements(replacements)) {
      install(fallback, true);
      return false;
    }
    from.pop();
    to.push(edit);
    snapshot.close();
    snapshot = buffer.snapshot();
    renewWrapIndex(provisional);
    const selection = backward ? edit.before : edit.after;
    const savedGroup = backward ? edit.groupBefore : edit.groupAfter;
    restoreSelectionGroup(savedGroup);
    const target = savedGroup ? normalizeCrlfSelection(selection) : selection;
    showSelection(selectionGroup?.ranges[selectionGroup.primary] ?? target, true);
    publishHistory();
    edit.onReplay?.(backward);
    return true;
  }

  function replayCommand(backward: boolean) {
    const available = history();
    if (!(backward ? available.sourceUndo : available.sourceRedo)) return false;
    input.focus({ preventScroll: true });
    return replay(backward);
  }

  // Native snapshots can locate a line without copying the document prefix.
  function position() {
    const selection = detached?.selection ?? selected();
    return positionAt(selection.direction === "backward" ? selection.start : selection.end);
  }

  function positionAt(offset: number) {
    const row = snapshot.lineAt(offset);
    const start = row === undefined ? undefined : snapshot.line(row)?.start;
    return row === undefined || start === undefined ? undefined : { line: row, character: offset - start };
  }

  function offsetAt({ line, character }: { line: number; character: number }) {
    if (!Number.isSafeInteger(line) || line < 0 || !Number.isSafeInteger(character) || character < 0) return;
    const row = snapshot.line(line);
    if (row && character <= contentEnd(row) - row.start) return row.start + character;
  }

  function visibleRows() {
    if (detached) return [];
    const top = verticalViewport.top;
    const first = logicalAt(top);
    const last = logicalAt(top + Math.max(0, viewport.clientHeight - 1));
    const end = Math.min(snapshot.lines, (wrapRows?.paragraphs.get(last)?.last ?? last) + 1);
    const rows: { line: number; start: number; end: number; y: number }[] = [];
    for (let line = first; line < end; line++) {
      const span = snapshot.line(line);
      if (span) rows.push({ line, ...span, y: lineTop(line) - top });
    }
    return rows;
  }

  function visiblePreviewOffsets(): Span | undefined {
    if (detached || viewport.clientHeight === 0) return undefined;
    // The readable fallback is still one long row while its wrap job runs.
    // Its bounds cannot authorize decoding every offscreen inline preview.
    if (measuringLongWrapRow !== undefined && longWrapRowIsVisible(measuringLongWrapRow)) return undefined;
    const top = verticalViewport.top;
    const bottom = top + viewport.clientHeight - 1;
    const first = visualSliceAtY(Math.min(snapshot.lines - 1, logicalAt(top)), top);
    const last = visualSliceAtY(Math.min(snapshot.lines - 1, logicalAt(bottom)), bottom);
    if (!first || !last) return undefined;
    const start = Math.max(first.start, window.start);
    const end = Math.min(last.end, window.source(window.text.length));
    return start < end ? { start, end } : undefined;
  }

  function sourceY(offset: number) {
    if (detached) return undefined;
    const row = snapshot.lineAt(offset);
    const part = row === undefined ? undefined : visualSlice(row, offset);
    return part ? part.y - verticalViewport.top : undefined;
  }

  function projectionAvailable(range: Span) {
    if (detached || composing || range.start >= range.end) return false;
    const selection = selected();
    return (selection.start > range.end || selection.end < range.start)
      && !buffer.remoteCarets?.().some(caret => range.start <= caret.offset && caret.offset <= range.end);
  }

  // A block can mask only complete authored rows in the native input window.
  function blockRect(range: Span) {
    const first = snapshot.lineAt(range.start), last = snapshot.lineAt(range.end);
    if (first === undefined || last === undefined) return;
    const y = lineTop(first) - verticalViewport.top;
    if (wrapRows?.paragraphs.has(first) || wrapRows?.paragraphs.has(last)) return;
    const height = layoutTop(last + 1) - lineTop(first);
    const width = viewport.clientWidth;
    if (y < 0 || y + height > viewport.clientHeight || width <= 0) return;
    const head = snapshot.line(first), tail = snapshot.line(last);
    if (!head || !tail) return;
    const stop = contentEnd(tail);
    if (range.end > stop || !projectionAvailable({ start: head.start, end: stop })) return;
    const from = window.local(head.start), start = window.local(range.start);
    const end = window.local(range.end), to = window.local(stop);
    if (from === undefined || start === undefined || end === undefined || to === undefined) return;
    if (!/^[\t ]*$/.test(window.text.slice(from, start)) || !/^[\t ]*$/.test(window.text.slice(end, to))) return;
    return { x: 0, y, width, height };
  }

  function inlineRect(range: Span) {
    if (!projectionAvailable(range)) return;
    return sourceInlineRect(range);
  }

  function occurrenceRect(range: Span) {
    if (detached || composing || range.start >= range.end) return;
    return sourceInlineRect(range);
  }

  function caretRect(offset: number) {
    if (detached || composing) return;
    return sourceInlineRect({ start: offset, end: offset });
  }

  function lineCount() { return snapshot.lines; }

  function lineLength(index: number) {
    const line = snapshot.line(index);
    return line ? contentEnd(line) - line.start : 0;
  }

  function scrollToLine(index: number) {
    if (detached || composing || !snapshot.line(index)) return;
    const top = lineTop(index) - (viewport.clientHeight - ROW_HEIGHT) / 2;
    verticalViewport.top = Math.max(0, top);
  }

  function sourceInlineRect(range: Span) {
    const row = snapshot.lineAt(range.start);
    if (row === undefined) return;
    const line = snapshot.line(row);
    const part = visualSlice(row, range.start);
    if (!line || !part || range.end > part.end) return;
    const y = part.y - verticalViewport.top;
    if (y < 0 || y + ROW_HEIGHT > viewport.clientHeight) return;
    const from = nativePartStart(Math.max(part.start, window.start), part.continuation);
    const to = window.local(Math.min(part.end, window.source(window.text.length)), true);
    const start = window.local(range.start), end = window.local(range.end, true);
    if (from === undefined || to === undefined || start === undefined || end === undefined || start < from || end > to) return;
    if (!inlineMeasure) {
      inlineMeasure = input.ownerDocument.createElement("span");
      inlineMeasure.className = measure.className;
      overlay.append(inlineMeasure);
    }
    if (measuredInline?.window !== window || measuredInline.row !== part.y) {
      const node = input.ownerDocument.createTextNode(window.text.slice(from, to) || "\u200b");
      inlineMeasure.replaceChildren(node);
      measuredInline = { window, row: part.y, node };
    }
    const { node } = measuredInline;
    const selectedText = input.ownerDocument.createRange();
    selectedText.setStart(node, start - from);
    selectedText.setEnd(node, end - from);
    const rects = selectedText.getClientRects();
    if (rects.length !== 1) return;
    const rect = rects[0];
    const left = input.getBoundingClientRect().left - viewport.getBoundingClientRect().left
      + parseFloat(view.getComputedStyle(input).paddingLeft) - input.scrollLeft;
    const x = left + rect.left - inlineMeasure.getBoundingClientRect().left;
    if (x < 0 || (rect.width <= 0 && range.start !== range.end) || x + rect.width > viewport.clientWidth) return;
    return { x, y, width: rect.width, height: ROW_HEIGHT };
  }

  function revealLocation(row: number, character = 0, end?: {row: number; character: number}) {
    historyRun = undefined;
    if (detached || composing || !Number.isSafeInteger(row) || row < 0
      || !Number.isSafeInteger(character) || character < 0) return false;
    const line = snapshot.line(row);
    if (!line) return false;
    const offset = line.start + character;
    if (offset > contentEnd(line) || snapshot.lineAt(offset) !== row) return false;
    interaction++;
    input.focus({ preventScroll: true });
    verticalGoal = undefined;
    const endLine = end && snapshot.line(end.row);
    const head = end && endLine && end.character >= 0 && endLine.start + end.character <= contentEnd(endLine)
      ? Math.max(offset, endLine.start + end.character) : offset;
    showSelection({ start: offset, end: head, direction: head === offset ? "none" : "forward" }, true);
    return true;
  }

  function selectRange(range: SelectionTarget) {
    historyRun = undefined;
    if (detached || composing || !Number.isSafeInteger(range.start) || !Number.isSafeInteger(range.end)
      || range.start < 0 || range.end < range.start || range.end > snapshot.length
      || snapshot.lineAt(range.start) === undefined || snapshot.lineAt(range.end) === undefined) return false;
    clearSelectionGroup();
    interaction++;
    verticalGoal = undefined;
    const direction = range.direction ?? "forward";
    showSelection({ ...range, direction }, true);
    buffer.publishCaret?.(snapshot, direction === "backward" ? range.start : range.end);
    return true;
  }

  function canSelectGroup() {
    return !detached && !composing && !input.readOnly && !buffer.localHistory && !!buffer.replaceMany;
  }

  function sameGroupPrimary(group: SelectionGroup, selection: Selection) {
    const primary = group.ranges[group.primary];
    return primary.start === selection.start && primary.end === selection.end &&
      (primary.start === primary.end || (primary.direction === "backward") === (selection.direction === "backward"));
  }

  function activeSelectionGroup() {
    if (selectionGroup && (!canSelectGroup() || !sameGroupPrimary(selectionGroup, selected()))) clearSelectionGroup();
    return selectionGroup;
  }

  function groupSelectionChanged() {
    // A projected selection can emit events while the textarea is still
    // installing its value. Observe the settled selection on the next frame.
    if (selectionGroup) scheduleCarets();
  }

  function clearSelectionGroup() {
    if (!selectionGroup) return;
    selectionGroup = undefined;
    groupMarks.replaceChildren();
  }

  function showSelectionGroup(group: SelectionGroup) {
    clearSelectionGroup();
    selectionGroup = group.ranges.length > 1 ? group : undefined;
    interaction++;
    historyRun = undefined;
    verticalGoal = undefined;
    showSelection(group.ranges[group.primary], true);
  }

  function splitsCrlf(at: number) {
    return at > 0 && at < snapshot.length && snapshot.read({ start: at - 1, end: at + 1 }) === "\r\n";
  }

  function normalizeCrlfSelection(selection: Selection) {
    const { start, end } = selection;
    return { ...selection, start: start + Number(splitsCrlf(start)), end: end + Number(splitsCrlf(end)) };
  }

  function restoreSelectionGroup(group: SelectionGroup | undefined) {
    clearSelectionGroup();
    if (!group || !canSelectGroup()) return;
    const ranges: Selection[] = [];
    let primary = 0;
    for (const [index, original] of group.ranges.entries()) {
      const range = normalizeCrlfSelection(original);
      const previous = ranges.at(-1);
      if (!previous || previous.start !== range.start || previous.end !== range.end) ranges.push(range);
      if (index === group.primary) primary = ranges.length - 1;
    }
    if (ranges.length > 1) selectionGroup = { ...group, ranges, primary };
  }

  function selectMatches(matches: readonly Span[]) {
    if (!canSelectGroup() || !matches.length || matches.length > SOURCE_SELECTION_LIMIT) return false;
    const ranges: Selection[] = [];
    const selection = selected();
    const origin = selection.direction === "backward" ? selection.start : selection.end;
    let primary = -1, previous: Span | undefined;
    for (const { start, end } of matches) {
      if (!Number.isSafeInteger(start) || !Number.isSafeInteger(end) || start < 0 || end < start ||
        (previous && (start < previous.end || start === previous.start)) || splitsCrlf(start) || splitsCrlf(end) ||
        snapshot.lineAt(start) === undefined || snapshot.lineAt(end) === undefined) return false;
      if (primary < 0 && (end > origin || start === origin)) primary = ranges.length;
      previous = { start, end };
      ranges.push({ start, end, direction: start === end ? "none" : "forward" });
    }
    showSelectionGroup({ ranges, primary: Math.max(0, primary) });
    return true;
  }

  function clampedColumn(line: number, column: number) {
    const row = snapshot.line(line);
    if (!row) return;
    const point = Math.min(row.start + column, contentEnd(row));
    if (snapshot.lineAt(point) !== undefined) return point;
    if (point > row.start) return point - 1;
  }

  function selectRectangle() {
    if (!canSelectGroup()) return false;
    const selection = selected();
    const first = positionAt(selection.start), last = positionAt(selection.end);
    if (!first || !last || last.line <= first.line || last.line - first.line >= SOURCE_SELECTION_LIMIT) return false;
    const left = Math.min(first.character, last.character), right = Math.max(first.character, last.character);
    const ranges: Selection[] = [];
    for (let line = first.line; line <= last.line; line++) {
      const start = clampedColumn(line, left), end = clampedColumn(line, right);
      if (start === undefined || end === undefined) return false;
      ranges.push({ start, end, direction: start === end ? "none" : selection.direction === "backward" ? "backward" : "forward" });
    }
    showSelectionGroup({ ranges, primary: selection.direction === "backward" ? 0 : ranges.length - 1 });
    return true;
  }

  function addCursor(direction: -1 | 1) {
    if (!canSelectGroup()) return false;
    const active = activeSelectionGroup();
    const ranges = active?.ranges ?? [selected()];
    if (ranges.length >= SOURCE_SELECTION_LIMIT) return false;
    const outer = direction < 0 ? ranges[0] : ranges[ranges.length - 1];
    const head = positionAt(outer.direction === "backward" ? outer.start : outer.end);
    const line = snapshot.lineAt(direction < 0 ? outer.start : outer.end);
    if (!head || line === undefined || line + direction < 0 || line + direction >= snapshot.lines) return false;
    const goalColumn = active?.goalColumn ?? head.character;
    const at = clampedColumn(line + direction, goalColumn);
    if (at === undefined) return false;
    const added = { start: at, end: at, direction: "none" as const };
    showSelectionGroup(direction < 0 ? { ranges: [added, ...ranges], primary: 0, goalColumn }
      : { ranges: [...ranges, added], primary: ranges.length, goalColumn });
    return true;
  }

  function adjacentGrapheme(at: number, direction: -1 | 1): Span | undefined {
    if (direction < 0 ? at === 0 : at === snapshot.length) return { start: at, end: at };
    const row = snapshot.lineAt(at);
    let line = row === undefined ? undefined : snapshot.line(row);
    if (direction < 0 && row !== undefined && row > 0 && line?.start === at) line = snapshot.line(row - 1);
    if (!line || line.end - line.start > MAX_WINDOW_UNITS) return;
    const text = snapshot.read(line);
    if (!text) return;
    const neighbor = at - line.start - Number(direction < 0);
    const cluster = graphemes?.segment(text).containing(neighbor);
    if (cluster) return { start: line.start + cluster.index, end: line.start + cluster.index + cluster.segment.length };
    const paired = text[neighbor] === "\n" && text[neighbor - 1] === "\r";
    const start = neighbor - Number(paired || isInsidePair(text, neighbor));
    const end = start + (text.slice(start, start + 2) === "\r\n" || isInsidePair(text, start + 1) ? 2 : 1);
    if (start >= 0 && end <= text.length) return { start: line.start + start, end: line.start + end };
  }

  // Some browsers report committed text only through input. Require the
  // observed change to target the old primary range before replaying it.
  function applyObservedGroupInput(kind?: string) {
    if (!selectionGroup || !canSelectGroup() || compositionSelection) return false;
    const primary = selectionGroup.ranges[selectionGroup.primary];
    const typing = kind === "insertText" || kind === "insertLineBreak" || kind === "insertParagraph";
    const direction = kind === "deleteContentBackward" ? -1 : kind === "deleteContentForward" ? 1 : undefined;
    if (!typing && !direction) return false;
    const source = direction && primary.start === primary.end ? adjacentGrapheme(primary.start, direction) : primary;
    if (!source) return false;
    const start = window.local(source.start), end = window.local(source.end, start !== undefined && source.start !== source.end);
    if (start === undefined || end === undefined) return false;
    const edit = changedSpan(window.text, input.value, { start, end });
    if (edit.old.start !== start || edit.old.end !== end || (direction && edit.text)) return false;
    install(primary, true);
    editSelectionGroup(edit.text, direction);
    return true;
  }

  function editSelectionGroup(text: string, direction?: -1 | 1) {
    const group = activeSelectionGroup();
    if (!group) return false;
    const changes: SourceChange[] = [];
    const ranges: Selection[] = [];
    let shift = 0, through = 0, primary = 0;
    for (const [index, selectedRange] of group.ranges.entries()) {
      const range = direction && selectedRange.start === selectedRange.end
        ? adjacentGrapheme(selectedRange.start, direction) : selectedRange;
      if (!range || range.start < through) return false;
      through = range.end;
      const removed = snapshot.read(range);
      if (removed === undefined) return false;
      let inserted = text;
      if (text.includes("\n")) {
        const row = snapshot.lineAt(range.start), line = row === undefined ? undefined : snapshot.line(row);
        const eol = line && line.end - contentEnd(line) === 2 ? "\r\n" : "\n";
        inserted = text.replace(/\r?\n/g, eol);
      }
      if (removed !== inserted) changes.push({ at: range.start, removed, inserted });
      const at = range.start + inserted.length + shift;
      shift += inserted.length - removed.length;
      if (ranges.at(-1)?.end !== at) ranges.push({ start: at, end: at, direction: "none" });
      if (index === group.primary) primary = ranges.length - 1;
    }
    const after = { ranges, primary };
    if (!changes.length) { showSelectionGroup(after); return true; }
    return commit({ changes, before: group.ranges[group.primary], after: ranges[primary],
      groupBefore: group, groupAfter: after }, true);
  }

  function replaceMatch(range: Span, expected: string, replacement: string, reveal = true) {
    if (detached || composing || input.readOnly || snapshot.read(range) !== expected) return false;
    if (expected === replacement) return true;
    const end = range.start + replacement.length;
    return commit({ changes: [{ at: range.start, removed: expected, inserted: replacement }], before: selected(),
      after: { start: end, end, direction: "none" } }, reveal);
  }

  function replaceMatches(changes: readonly SourceChange[], selection?: SelectionTarget, onReplay?: SourceEdit["onReplay"]) {
    if (detached || composing || input.readOnly || !changes.length) return false;
    if (changes.some(({ at, removed }) => snapshot.read({ start: at, end: at + removed.length }) !== removed)) return false;
    const before = selected();
    if (selection) {
      const length = changes.reduce((size, edit) => size + edit.inserted.length - edit.removed.length, snapshot.length);
      if (![selection.start, selection.end].every(offset => Number.isSafeInteger(offset) && offset >= 0 && offset <= length)
        || selection.start > selection.end) return false;
      return commit({ changes, before, after: { ...selection, direction: selection.start === selection.end ? "none" : selection.direction ?? "forward" }, onReplay });
    }
    function translate(offset: number) {
      let delta = 0;
      for (const { at, removed, inserted } of changes) {
        if (offset <= at) break;
        if (offset < at + removed.length) return at + delta + inserted.length;
        delta += inserted.length - removed.length;
      }
      return offset + delta;
    }
    const after = { start: translate(before.start), end: translate(before.end), direction: before.direction };
    return commit({ changes, before, after });
  }

  function showSelection(selection: Selection, revealCaret: boolean) {
    if (revealCaret) {
      const caret = selection.direction === "backward" ? selection.start : selection.end;
      const line = snapshot.lineAt(caret);
      const y = line === undefined ? undefined : visualSlice(line, caret, selection.upstream)?.y;
      if (y !== undefined && (y < verticalViewport.top || y + ROW_HEIGHT > verticalViewport.top + viewport.clientHeight)) {
        wrapAnchor = undefined;
        updateScrollHeight();
        verticalViewport.top = y;
      }
    }
    install(selection, true, revealCaret);
  }

  const releaseRemote = buffer.observeRemote?.((track) => {
    const selection = detached?.selection ?? selected();
    const populated = snapshot.length !== 0;
    const start = populated ? track(selection.start) : undefined;
    const end = selection.start === selection.end ? start : track(selection.end, false);
    const top = detached?.top ?? verticalViewport.top;
    const lineOffset = snapshot.line(detached?.logicalTop ?? logicalAt(top))?.start;
    const origin = !populated || lineOffset === undefined ? undefined : track(lineOffset);
    return () => {
      // These transactions use absolute source offsets from the old revision.
      undo.length = redo.length = 0;
      historyRun = undefined;
      verticalGoal = undefined;
      clearSelectionGroup();
      cancelDrag();
      snapshot.close();
      snapshot = buffer.snapshot();
      renewWrapIndex();
      const line = origin?.();
      const row = line === undefined ? undefined : snapshot.lineAt(line);
      const a = start?.() ?? Math.min(selection.start, snapshot.length);
      const b = end?.() ?? Math.min(selection.end, snapshot.length);
      const mapped = { ...selection, start: Math.min(a, b), end: Math.max(a, b) };
      const mappedTop = row === undefined ? top : lineTop(row) + top % ROW_HEIGHT;
      if (detached) {
        // Detached browser nodes have no scroll geometry. Keep translating
        // authored anchors in the retained state and restore them on attach.
        detached.selection = mapped;
        detached.top = mappedTop;
        detached.logicalTop = row;
        return;
      }
      // Update spacer height before restoring the viewport anchor.
      updateScrollHeight();
      if (row !== undefined) verticalViewport.top = mappedTop;
      if (row !== undefined && wrapRows) wrapAnchor = { row, inset: top % ROW_HEIGHT };
      install(mapped, true);
      publishHistory();
    };
  });
  const compositionStart = () => {
    if (composing) return;
    clearSelectionGroup();
    historyRun = undefined;
    // Subsequent beforeinput events address the marked draft. Retain the
    // original window range so the final diff cannot reinterpret a folded CRLF.
    compositionSelection = { source: selected(), local: parked ? undefined : {
      start: input.selectionStart, end: input.selectionEnd,
    } };
    pending = undefined;
    composing = true;
    interaction++;
    buffer.deferRemote?.(true);
    publishHistory();
  };
  const compositionEnd = (event: CompositionEvent) => {
    composing = false;
    if (compositionSelection && event.data === "") {
      // A canceled native preedit can delete its provisional selection. The
      // source was private throughout; restore it without creating history.
      pending = undefined;
      install(compositionSelection.source, true);
    } else if (parked && parked.start !== parked.end && event.data && input.value !== window.text) {
      pending = undefined;
      replaceSelection(parked, window.replacement(event.data));
    } else {
      update();
    }
    compositionSelection = undefined;
    buffer.deferRemote?.(false);
    setSoftWrap(requestedSoftWrap);
    setProseParagraphs(requestedParagraphs);
    applyCodeWindow();
    if (fontProbe.getBoundingClientRect().width !== fontProbeWidth) resize();
    scheduleCarets();
    publishHistory();
  };
  const observer = new ResizeObserver(resize);
  observer.observe(viewport);
  observer.observe(fontProbe);
  viewport.addEventListener("scroll", scroll);
  viewport.addEventListener("wheel", wheel, { passive: false });
  input.addEventListener("scroll", nativeHorizontalScroll);
  input.addEventListener("pointerdown", pointer);
  view.addEventListener("pointermove", dragMove, true);
  view.addEventListener("mousemove", suppressNativeDrag, true);
  view.addEventListener("pointerup", dragStop, true);
  view.addEventListener("pointercancel", dragStop, true);
  view.addEventListener("blur", cancelDrag);
  input.addEventListener("keydown", key);
  input.addEventListener("selectionchange", groupSelectionChanged);
  input.addEventListener("select", groupSelectionChanged);
  input.addEventListener("beforeinput", beforeInput);
  input.addEventListener("input", update);
  input.addEventListener("dragstart", beginNativeMove);
  input.addEventListener("drop", landNativeMove);
  input.addEventListener("dragend", endNativeMove);
  input.addEventListener("copy", copyOrCut);
  input.addEventListener("cut", copyOrCut);
  input.addEventListener("paste", paste);
  input.addEventListener("compositionstart", compositionStart);
  input.addEventListener("compositionend", compositionEnd);
  if (presence || buffer.publishCaret) {
    input.addEventListener("focus", activateCaret);
    input.addEventListener("select", scheduleCarets);
    input.addEventListener("selectionchange", scheduleCarets);
    input.addEventListener("keyup", scheduleCarets);
    input.addEventListener("pointerup", scheduleCarets);
    input.addEventListener("scroll", scheduleCarets);
  }
  const initial = buffer.initialCaret?.();
  if (detached) resume();
  else if (initial !== undefined && snapshot.lineAt(initial) !== undefined) {
    showSelection({ start: initial, end: initial, direction: "none" }, true);
  } else resize();
  function captureNavigationViewport(): SourceViewport | undefined {
    if (composing || detached) return;
    return { selection: selected(), top: verticalViewport.top, left: viewport.scrollLeft, inputLeft: input.scrollLeft,
      logicalTop: softWrap ? logicalAt(verticalViewport.top) : undefined };
  }

  function suspend() {
    historyRun = undefined;
    if (detached) return true;
    const saved = captureNavigationViewport();
    // Uncommitted IME input cannot be carried into a different tab focus.
    if (!saved) return false;
    detached = saved;
    clearSelectionGroup();
    pending = undefined;
    cancelLongWrap();
    releaseCodeContext();
    hasCaret = false;
    buffer.publishCaret?.(snapshot, undefined);
    cancelDrag();
    if (caretFrame !== undefined) { cancelAnimationFrame(caretFrame); caretFrame = undefined; }
    return true;
  }
  function resume() {
    const saved = detached;
    if (!saved) return;
    detached = undefined;
    installViewport(saved);
    publishHistory();
  }

  // Navigation restores the same coordinates as remounting a retained tab.
  // This changes the native view only, leaving draft bytes and undo entries in place.
  function restoreNavigationViewport(saved: SourceViewport) {
    if (detached || composing || snapshot.lineAt(saved.selection.start) === undefined ||
      snapshot.lineAt(saved.selection.end) === undefined) return false;
    historyRun = undefined;
    verticalGoal = undefined;
    wrapAnchor = undefined;
    interaction++;
    input.focus({ preventScroll: true });
    installViewport(saved);
    scheduleCarets();
    return true;
  }

  function installViewport(saved: SourceViewport) {
    updateScrollHeight();
    verticalViewport.top = saved.top;
    viewport.scrollLeft = saved.left;
    install(saved.selection, true);
    // Recreated panes need a measured spacer before the browser can pan.
    if (horizontal && viewport.scrollLeft !== saved.left) {
      viewport.scrollLeft = saved.left;
      install(saved.selection, true);
    } else if (!horizontal) input.scrollLeft = saved.inputLeft;
  }
  function dispose() {
    cancelDrag();
    cancelLongWrap();
    releaseCodeContext();
    overlay.remove();
    observer.disconnect();
    viewport.removeEventListener("scroll", scroll);
    viewport.removeEventListener("wheel", wheel);
    input.removeEventListener("scroll", nativeHorizontalScroll);
    input.removeEventListener("pointerdown", pointer);
    view.removeEventListener("pointermove", dragMove, true);
    view.removeEventListener("mousemove", suppressNativeDrag, true);
    view.removeEventListener("pointerup", dragStop, true);
    view.removeEventListener("pointercancel", dragStop, true);
    view.removeEventListener("blur", cancelDrag);
    input.removeEventListener("keydown", key);
    input.removeEventListener("selectionchange", groupSelectionChanged);
    input.removeEventListener("select", groupSelectionChanged);
    input.removeEventListener("beforeinput", beforeInput);
    input.removeEventListener("input", update);
    input.removeEventListener("dragstart", beginNativeMove);
    input.removeEventListener("drop", landNativeMove);
    input.removeEventListener("dragend", endNativeMove);
    input.removeEventListener("copy", copyOrCut);
    input.removeEventListener("cut", copyOrCut);
    input.removeEventListener("paste", paste);
    input.removeEventListener("compositionstart", compositionStart);
    input.removeEventListener("compositionend", compositionEnd);
    if (presence || buffer.publishCaret) {
      input.removeEventListener("focus", activateCaret);
      input.removeEventListener("select", scheduleCarets);
      input.removeEventListener("selectionchange", scheduleCarets);
      input.removeEventListener("keyup", scheduleCarets);
      input.removeEventListener("pointerup", scheduleCarets);
      input.removeEventListener("scroll", scheduleCarets);
      if (caretFrame !== undefined) cancelAnimationFrame(caretFrame);
      releaseCarets?.();
      buffer.publishCaret?.(snapshot, undefined);
    }
    releaseRemote?.();
    buffer.deferRemote?.(false);
    snapshot.close();
  }
  return {
    suspend, resume, dispose, history, publishHistory, replayCommand, position, positionAt, sourceOffsetAtPoint, offsetAt, isComposing: () => composing,
    revealLocation, captureNavigationViewport, restoreNavigationViewport, visibleRows, visiblePreviewOffsets, sourceY, inlineRect, occurrenceRect, caretRect, blockRect,
    lineCount, lineLength, scrollToLine,
    setSoftWrap, setProseParagraphs,
    get softWrap() { return softWrap; },
    selection: selected, selectRange, selectMatches, selectRectangle, addCursor,
    groupActive: () => !!selectionGroup && canSelectGroup(), clearSelectionGroup, replaceMatch, replaceMatches, setSourceInput, setInputPlanner,
    get interaction() { return interaction; },
    session: () => detached && { viewport: detached, undo, redo },
  };
}
