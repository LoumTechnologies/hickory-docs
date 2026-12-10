<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Retain the editor instance while moving a document

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

CodeMirror owns typing, selection, scroll and undo. Cache the editor by buffer identity and move its existing DOM between hosts. Buffer notifications update the status, not React-controlled document text. A source move reconfigures the cached editor’s address attribute while retaining the same DOM, selection, scroll and text history.

The minimap reserves forty units beside the text rather than overlaying readable lines. Its navigation changes scroll, never saved bytes. Language controls float over the editor and do not reflow it. Browser capabilities use the existing LSP client and its snapshot guards; native keyword and word-list previews deliberately do not claim semantic results. Native styling does not replace text, preserving the platform undo and selection model. Preview coloring skips very large files instead of delaying readable text indefinitely.

The parser is an independent background capability. Until it loads, literate debugger controls and rich parsing remain detached from the existing editor; a rejected load leaves readable source available. Each rich owner also awaits parser readiness, so a fast file open cannot invoke synchronous parsing before WebAssembly initialization.

The standalone source pane and the live room use the same source-wrap setting.
The live room can start wrapping from its saved preview. Promotion or a peer
edit retires the preview's lexical scan and preserves the mounted source selection.

Text from the initial read remains selectable while ownership is pending.
When the same buffer acquires authoritative edit access, reconfigure the
mounted editor's permission facet in place. If disk changed between reads,
apply only the changed text through a CodeMirror transaction outside undo
history before enabling input.

After text is visible, Markdown files load and attach the existing display-only prose decorations independently of LSP. Headings, bold and italic update with typing without rewriting source or rebuilding the editor. Fenced code stays literal; plain files keep their original appearance.

Search uses CodeMirror’s native search transactions and keymap. The panel is an absolute overlay, so showing it cannot resize the cached editor. Literal search treats backslashes as text; regex mode enables capture replacements. Read-only policy stays in editor state and search navigation reveals folded matches.

The editor installs CodeMirror folding with its initial text. A linear indentation scan supplies regions without waiting for a parser or server; the existing LSP compartment may add language-specific regions later. Markdown ATX and Setext headings also fold through their next peer or ancestor; fenced and Hickory literal payloads suppress heading discovery. A dedicated left gutter shows − on expanded headers and + on collapsed headers. CodeMirror anchors these controls to its measured lines. Folding changes editor decorations rather than buffer bytes, and the existing cached view keeps folds across tab moves. Debug launch actions keep their separate right-hand rail.

Tab inserts a detected indentation unit at the next stop, while selections use the editor’s block indentation. Nonblank leading whitespace selects tabs or the greatest common divisor of space indents; empty files default to four spaces. This policy is available immediately, before language services arrive.

Indentation inference samples at most 200 initial lines and 16,384 characters.
Keep that work bounded now that Backspace can request the same policy as Tab;
large-file keystrokes must not repeatedly split the entire document. The sample
is a heuristic, not authoritative formatter configuration.

## Move through identifiers without replacing native editing

Keep Ctrl and Alt/Option independent, persisted editor preferences. Platform default
leaves the key with the host; custom movement touches only the document selection,
including read-only documents. Whole identifiers include underscores; pieces stop
at underscore gaps, camel-case transitions, acronym endings and number runs. Shift
retains the anchor so reversing direction contracts a selection before extending it.
Only the adjacent logical line is scanned; no parser, language service or document
rebuild runs for these arrows. Composition and unrelated modifier combinations stay
with the native editor. This is logical source movement, not visual bidi navigation;
platform default remains available for native linguistic and visual navigation.
Settings live in existing menus, keeping readable text spatially stable.

Smart Enter delegates to the [shared indentation mechanism](../../../../smart-enter.md), then
applies one ordinary edit and its proposed caret. The complete replacement range,
including whitespace before an existing closer, passes the same hidden-source,
composition and permission checks as other edits. Changing the persisted Enter
mode affects open editors; the platform retains its own undo transaction.

Standalone CSV uses the same isolated stylesheet as inline rich widgets. Mount its established grid in a stable shadow root so empty cells, resize handles and menus retain their real geometry without importing the full workspace theme into the simple shell. Loading this optional surface never replaces the cached source editor or its undo history.

CSV opens as editable text. Load the grid and its stylesheet together in the
background, then enable the existing view switch. A completed download only
enables that switch. Changing views requires a person to invoke it, so a slow
grid can never take focus from a person already editing the file.

## Separate semantic questions from their controls

A provider can answer with locations, nested document symbols, flat workspace symbols or call-hierarchy items. Normalize those shapes to named source locations once. Outlines inherit the queried document identity; workspace symbols and calls must carry their own identity. Caller/callee reads prepare provider items before asking for incoming and outgoing calls. The origin lease stays current through preparation so an obsolete reply cannot start the follow-up. A simple identifier from a named result travels with its source position. The host checks the exact identifier and its boundaries on a different file before activating it.

The Rust pane uses the same location dialog as CodeMirror. It captures the
native selection and interaction before the request. A local Peek reads a
bounded span from that exact draft and leaves the editor in place. Choosing
a jump uses the workspace's guarded open, so a late reply cannot activate
a foreign file after the originating selection changed.

The workspace buffer owns its language session, matching Apple and Android. Hiding a tab must not close the provider's document and erase usages or unsaved semantic knowledge. A small per-buffer subscription lets a mounted editor borrow current capabilities and diagnostics without owning their lifecycle; standalone document surfaces retain their existing local session. Provider attachment still follows readable text, and removing a buffer or unmounting the workspace closes its owner.

Use the engine's document identity for literate controls and source folding.
The same retained main can use a literal non-Markdown filename. The usual
Markdown extension still provides a presentation hint while metadata loads.

A query identifies a language-provider operation; its answer is a list of source locations. Menus and floating results consume these values without owning the LSP session or pane layout. Admit only authored workspace URI paths for opening. Other provider identities remain visible as unsupported results. Each request captures source, selection, provider and a monotonic ticket; late answers never navigate or replace a newer query. No query edits or saves text.

The Launch profiles control requests the catalog only when invoked. Command
profiles use the same source and catalog revision as Debug, then hand the
new session to the workspace terminal. Opening and typing in a source buffer
do not request the catalog.

<ui:copy id="simple-browser-semantic-locations">
import { useElementAuthoring } from './ElementAuthoring';
import { useAuthorshipPaint, type RecordedAuthorship } from "../lib/attribution";
import { applyDesktopSelection } from "./DesktopSourceSelection";
import {sourceText,authoredSource,authoredTransactionSource,authoredOffset,editorOffset,editorOffsetIn,authoredChanges,authoredInsert,authoredReplacement,type AuthoredEdit} from './SourceText';
import {sourceSnippets,moveSourceSnippet,finishSourceSnippet,openSourceSnippetChoices,sourceSnippetMenuState,readSourceEditorIntent,dispatchSourceSnippetTransactions} from './SourceSnippets';
import {useCoverageLineActions} from "./SourceCoverage";
import {useSourceTestLineActions} from "./SourceTestGutters";
import {useBuildProblemLineActions} from "./Problems";
import { lazy, Suspense, useEffect, useId, useLayoutEffect, useMemo, useRef, useState, useSyncExternalStore } from "react";
import { semanticQueries, semanticPath, semanticLocations, querySemanticLocations, sourceOccurrences, sourceDiagnosticAt, sourceDiagnosticMarks, sourceInlayViewport, sourcePositionReader, sourceSemanticColors, type SemanticQuery, type SemanticLocation, type SourceDiagnosticMark } from "./Intelligence";
export { semanticQueries, semanticPath, semanticLocations, querySemanticLocations } from "./Intelligence";
export type { SemanticQuery, SemanticLocation } from "./Intelligence";
const terminalReadings = new WeakMap<Buffer, { revision: number; id: string; at: number; program: string; text: string }>();
const semanticCommands = new WeakMap<Buffer, (query: SemanticQuery, text?: string) => void>();
export function openSemanticQuery(buffer: Buffer, query: SemanticQuery, text = "") { semanticCommands.get(buffer)?.(query, text); }

function semanticLocationName(location: SemanticLocation) {
  return location.name && /^[\p{ID_Start}_$][\p{ID_Continue}$]*$/u.test(location.name) ? location.name : undefined;
}

function SemanticLocationsPanel({ message, locations, current, close, open, peek }: {
  message: string; locations: SemanticLocation[]; current: boolean; close: () => void;
  open: (location: SemanticLocation, path: string) => void;
  peek?: { available: (location: SemanticLocation) => boolean; read: (location: SemanticLocation) => string | undefined };
}) {
  const panel = useRef<HTMLDivElement>(null);
  const [excerpt, setExcerpt] = useState<{ label: string; source: string }>();
  useEffect(() => { panel.current?.focus({ preventScroll: true }); }, []);
  return <div ref={panel} tabIndex={-1} className="simple-semantic-results" role="dialog" aria-label="Semantic locations"
    onKeyDown={event => { if (event.key === "Escape") { event.stopPropagation(); close(); } }}>
    <button type="button" aria-label="Close semantic locations" onClick={close}>×</button>
    <p role="status">{current ? message : "Source or cursor changed. Run the query again."}</p>
    {locations.map(location => {
      const path = semanticPath(location.uri);
      const label = `${location.name ? location.name + " · " : ""}${path ?? location.uri}:${location.range.start.line + 1}:${location.range.start.character + 1}`;
      return <div key={JSON.stringify([location.uri, location.range.start])}>
        <button type="button" disabled={!path || !current}
          title={!path ? "Save this draft to a workspace path to navigate from it." : !current ? "Refresh the reading against the current source before navigating." : undefined}
          onClick={() => { if (path && current) open(location, path); }}>{label}{!path ? " (unsupported target)" : ""}</button>
        {peek?.available(location) && <button type="button" disabled={!current} aria-label={`Peek at ${label}`} onClick={() => {
          const source = peek.read(location);
          if (source !== undefined) setExcerpt({ label, source });
        }}>Peek</button>}
      </div>;
    })}
    {current && excerpt && <pre aria-label={`Source near ${excerpt.label}`}>{excerpt.source}</pre>}
  </div>;
}

function RustSemanticNavigation({ buffer, pane }: { buffer: Buffer; pane: RustPane }) {
  const { client, uri, ready } = useSimpleLanguage(buffer);
  const [result, setResult] = useState<{
    ticket: number; current: () => boolean; message: string; locations: SemanticLocation[];
  }>();
  const ticket = useRef(0);
  const [, refreshOrigin] = useState(0);
  const { surface } = pane;
  useEffect(() => {
    const query = async (kind: SemanticQuery, text = "") => {
      const id = ++ticket.current;
      const prepared = captureRustSourceSelection(buffer), position = surface.position();
      const { sourceRevision, namespace, text: source, file: { path } } = buffer;
      const current = () => ticket.current === id && !!prepared?.current() && buffer.sourceRevision === sourceRevision &&
        buffer.namespace === namespace && buffer.file.path === path && buffer.text === source && !buffer.resourceDeleted;
      const base = { ticket: id, current, message: "Searching…", locations: [] as SemanticLocation[] };
      if (!prepared || !position) {
        setResult({ ...base, current: () => ticket.current === id, message: "Finish editing the current selection and retry." });
        return;
      }
      if (!client || !ready || !sameDocumentUri(uri, documentUri(path))) {
        setResult({ ...base, message: "Language services unavailable. Install a server for this workspace, then retry." });
        return;
      }
      setResult(base);
      try {
        const locations = await querySemanticLocations(client, uri, position, kind, text, current);
        if (current()) setResult({ ...base, locations, message: locations.length ? `${locations.length} locations` : "No results. The provider may still be indexing or may not support this query. Retry or choose another symbol." });
      } catch (error) {
        if (current()) setResult({ ...base, message: `${String(error)}. Retry language services.` });
      }
    };
    const command = (kind: SemanticQuery, text?: string) => { void query(kind, text); };
    semanticCommands.set(buffer, command);
    return () => {
      ticket.current++;
      if (semanticCommands.get(buffer) === command) semanticCommands.delete(buffer);
    };
  }, [buffer, surface, client, ready, uri]);
  const visible = !!result;
  useEffect(() => {
    if (!visible) return;
    const invalidate = () => refreshOrigin(value => value + 1);
    const events = ["input", "keydown", "pointerdown", "select", "selectionchange", "compositionstart"];
    for (const event of events) surface.input.addEventListener(event, invalidate);
    surface.viewport.addEventListener("scroll", invalidate);
    return () => {
      for (const event of events) surface.input.removeEventListener(event, invalidate);
      surface.viewport.removeEventListener("scroll", invalidate);
    };
  }, [surface, visible]);
  if (!result) return null;
  const close = () => {
    ticket.current++;
    setResult(undefined);
    focusSourceEditor(buffer);
  };
  return <SemanticLocationsPanel key={result.ticket} message={result.message} current={result.current()} locations={result.locations}
    close={close} open={(location, path) => {
      if (!result.current()) return;
      openProviderLocation(path, location.range.start.line + 1, location.range.start.character, result.current, semanticLocationName(location));
      setResult(undefined);
    }} peek={{
      available: location => sameDocumentUri(location.uri, uri),
      read: location => {
        if (!result.current() || !sameDocumentUri(location.uri, uri)) return;
        const { line, character } = location.range.start;
        const at = surface.offsetAt({ line, character });
        const first = surface.offsetAt({ line: Math.max(0, line - 2), character: 0 });
        const lastLine = Math.min(surface.lineCount() - 1, line + 2);
        const last = surface.offsetAt({ line: lastLine, character: surface.lineLength(lastLine) });
        const source = buffer.text;
        if (at === undefined || first === undefined || last === undefined || beforeSplitScalar(source, at) !== at) return;
        const from = Math.max(first, beforeSplitScalar(source, Math.max(0, at - 1800)));
        const to = beforeSplitScalar(source, Math.min(last, at + 1800));
        return source.slice(from, to);
      },
    }} />;
}


</ui:copy>

The mounted editor keeps normalized display lines beside the exact authored source field. Every authoritative source comparison and language-service coordinate crosses that boundary explicitly; local folding and indentation continue to inspect display text. Capability configuration attaches to the same state and cannot rewrite line endings or native undo. Raw clipboard separators pass through the authored edit builder before CodeMirror can normalize them.

<ui:copy id="simple-1a4a59fc95-0">
import { createPortal } from "react-dom";
import type { TablePanelProps } from "../components/TablePanel";
import { tableOpeningWithFormats } from "../lib/tableFormats";
import { smartEnter, enterMode, lineCommentMarker, sourceDelimiterPairs, sourcePairProposal, type SourcePair } from "./SmartEnter";
import { gutterIconLayout, layoutEditorGutters } from "../editor/gutterIconLayout";
import { ChangeSet, Compartment, EditorState, StateEffect, StateField, RangeSet, EditorSelection, Text, Transaction } from "@codemirror/state";
import { EditorView, Decoration, GutterMarker, ViewPlugin, lineNumberMarkers, keymap, drawSelection, lineNumbers, rectangularSelection, crosshairCursor } from "@codemirror/view";
import { addCursorAbove, addCursorBelow, defaultKeymap, history, historyKeymap, undo,redo,undoDepth,redoDepth,indentMore, indentLess,
  copyLineDown, deleteLine, isolateHistory, moveLineDown, moveLineUp } from "@codemirror/commands";
import { codeFolding, ensureSyntaxTree, foldKeymap, foldService, foldGutter, indentUnit, matchBrackets } from "@codemirror/language";
import { getStyleTags, tags as syntaxTags } from "@lezer/highlight";
import type { SyntaxNode, Tree } from "@lezer/common";
import { search, searchKeymap, openSearchPanel, SearchQuery, setSearchQuery } from "@codemirror/search";
import { completionKeymap, startCompletion } from "@codemirror/autocomplete";
import { useSimpleLanguage, useHasWorkspaceLanguages } from "./WorkspaceLanguages";
import { lspSupport, setLspDiagnostics, diagnosticRanges, hoverText } from "../lsp/cmLsp";
import { activeParameter, inlayText, lspFeatures, semanticLegend, signatureLabel } from "../lsp/cmLspFeatures";
import { decodeSemanticTokens, tokenRange, type SemanticToken } from "../lsp/semanticTokens";
import type { InlayHint } from "../lsp/client";
import type { LspRange } from "../lsp/positions";
import { LSP_KINDS, completionKindMark, completionPresentation, completionResolutionCapability, completions, providerCompletionMatches, providerCompletionTrigger, resolveCompletionDocumentation, sourceIdentifierPrefix } from "../lsp/completion";
import type { CompletionItem } from "../lsp/client";
import { desktopLinkedContext, planCompletion, planDesktopCompletion, planDesktopLinkedCompletion } from "./CompletionPlan";
import { completionExpansion } from "./SnippetExpansion";
import { advanceSnippet, beginSnippet, completeSnippet, editSnippet, nestSnippet, type SnippetSession } from "./SnippetSession";
import { createSourceSnippetHistory } from "./SourceSnippets";
import { prepareEditorChanges } from "../editor/textInput";
import {sourceCompletion} from "./SourceCompletion";
import {supportedSnippetTransformPrograms} from "./SnippetTransform";
import {resolveSnippetCompletion} from "./SnippetContext";
import {readCompletionAcceptance} from "../lsp/completionAcceptance";
import { positionToUtf16, utf16ToPosition } from "../lsp/positions";
import { sameDocumentUri,documentUri } from "../lsp/documentUri";
import { diagnosticBoundSource } from "../lsp/diagnosticRevision";
import { renderHoverMarkdown } from "../lsp/hoverMarkdown";
import { markdownTypography } from "../editor/markdownStyling";
import type { LspDiagnostic } from "../lsp/client";
import { requestContextualAction } from "./WorkspaceChangeEvents";
import { Buffer } from "./buffers";
import { hickLangReady, loadHickLang } from "../editor/hickLang";
import { languageExtensions, languageFromPath, parserForLanguage } from "../editor/languages";
import { isDebuggable, isRunOnlyScript, supportsBreakpoints } from "../debug/languages";
import { useFollowingDebugSession } from "../debug/plainDebugHosts";
import { IDLE_SESSION } from "../debug/useDebugger";
import { debugEditor, debugStateEffects, revealLine, breakpointLine, setRunOutput } from "../debug/cmDebug";
import { useGitComparison, useGitEditorComparison } from "./GitHistory";
import { simplePatchHunks } from "../lib/diff";
import { DebugLaunchRail } from "../debug/DebugRail";
import { DebugStrip } from "../debug/DebugStrip";
import { observationSourceChanged } from "../debug/observations";
import { api, request } from "../api/client";
import { isLaunchSettingsFile, launchWithProfiles, readLaunchProfileLines, type LaunchMode } from "../debug/launchProfiles";
import { claimRevealPosition, onRevealLine, openProviderLocation, openCapturedLocation, openDiagramLocation, workspaceLinkTarget, openFileLink } from "../lib/revealLine";
async function loadCsvGrid() {
  const [{ TablePanel }, css] = await Promise.all([import("../components/TablePanel"), loadCsvGridStyles()]);
  return { TablePanel, css };
}
async function loadCsvGridStyles() {
  // The selection handle must stay absolutely positioned inside the shadow
  // tree. Otherwise focusing a cell inserts an extra row of button height.
  const [base, fill] = await Promise.all([import("../styles.css?inline"), import("../components/TableFillHandle.css?inline")]);
  return base.default.replaceAll(":root", ":host") + fill.default + `
:host {
  --bg: var(--editor-background, Canvas);
  --bg-raised: var(--bg);
  --bg-sunken: var(--bg);
  --fg: var(--editor-foreground, CanvasText);
  color: var(--fg);
  background: var(--bg);
}`;
}
type CsvGridModules = Awaited<ReturnType<typeof loadCsvGrid>>;
async function loadRustTableGrid(markdown: boolean): Promise<CsvGridModules> {
  if (!markdown) return loadCsvGrid();
  const [{ MarkdownTable }, css] = await Promise.all([import("../components/MarkdownTable"), loadCsvGridStyles()]);
  return { TablePanel: MarkdownTable, css };
}
function CsvGrid({ modules: { TablePanel, css }, ...props }: TablePanelProps & { modules: CsvGridModules }) {
  const host = useRef<HTMLDivElement>(null);
  const [root, setRoot] = useState<ShadowRoot | null>(null);
  useLayoutEffect(() => { if (host.current) setRoot(host.current.shadowRoot ?? host.current.attachShadow({ mode: "open" })); }, []);
  return <div ref={host} className="simple-csv-grid">{root && createPortal(<><style>{css}</style><TablePanel {...props} /></>, root)}</div>;
}
export type WordNavigationMode = "native" | "word" | "pieces";
export function wordNavigationMode(modifier: "control" | "alt"): WordNavigationMode {
  try { const value = localStorage.getItem(`editor.${modifier}Arrow`); return value === "word" || value === "pieces" ? value : "native"; }
  catch { return "native"; }
}
export function simpleWordOffset(source: string, offset: number, forward: boolean, pieces: boolean): number {
  const probe = !forward && offset > 0 ? offset - 1 : offset;
  const start = probe === 0 ? 0 : source.lastIndexOf("\n", probe - 1) + 1;
  const newline = source.indexOf("\n", probe), end = newline < 0 ? source.length : newline + 1;
  const pattern = pieces ? /(?:\p{Lu}\p{M}*)+(?=\p{Lu}\p{M}*\p{Ll})|(?:\p{Lu}\p{M}*)?(?:\p{Ll}\p{M}*)+|(?:\p{Lu}\p{M}*)+|(?:\p{N}\p{M}*)+|\p{L}[\p{L}\p{M}\u200C\u200D]*/gu : /[\p{L}\p{N}_][\p{L}\p{M}\p{N}_\u200C\u200D]*/gu;
  const matches = [...source.slice(start, end).matchAll(pattern)];
  if (forward) return matches.map(match => start + match.index! + match[0].length).find(at => at > offset) ?? end;
  return matches.map(match => start + match.index!).filter(at => at < offset).pop() ?? start;
}
export function simpleWordMove(view: EditorView, forward: boolean, extend: boolean, mode: WordNavigationMode): boolean {
  if (mode === "native" || view.composing) return false;
  // CodeMirror keeps lines indexed, avoiding a whole-document copy on each arrow.
  const ranges = view.state.selection.ranges.map(range => {
    const probe = !forward && range.head > 0 ? range.head - 1 : range.head;
    const line = view.state.doc.lineAt(probe);
    const local = line.text + (line.to < view.state.doc.length ? "\n" : "");
    const head = !extend && !range.empty ? (forward ? range.to : range.from) : line.from + simpleWordOffset(local, range.head - line.from, forward, mode === "pieces");
    return extend ? EditorSelection.range(range.anchor, head) : EditorSelection.cursor(head);
  });
  view.dispatch({ selection: EditorSelection.create(ranges, view.state.selection.mainIndex), scrollIntoView: true, userEvent: "select" });
  return true;
}
const wordNavigationKeys = ["control", "alt"].flatMap(modifier => [false, true].flatMap(forward => [false, true].map(extend => ({
  key: `${modifier === "control" ? "Ctrl" : "Alt"}-${extend ? "Shift-" : ""}Arrow${forward ? "Right" : "Left"}`,
  run: (view: EditorView) => simpleWordMove(view, forward, extend, wordNavigationMode(modifier as "control" | "alt")),
}))));
// Infer from nonblank lines only: blank scratch lines must not change policy.
export function simpleIndent(source: string): string {
  const prefixes = source.slice(0, 16_384).split("\n").slice(0, 200).filter(line => line.trim()).map(line => line.match(/^[ \t]*/)![0]);
  if (prefixes.filter(prefix => prefix.startsWith("\t")).length > prefixes.filter(prefix => prefix.startsWith(" ")).length) return "\t";
  const widths = prefixes.filter(prefix => /^ +$/.test(prefix)).map(prefix => prefix.length);
  const gcd = (a: number, b: number): number => b ? gcd(b, a % b) : a;
  const width = widths.reduce(gcd, 0);
  return " ".repeat(width > 0 && width <= 8 ? width : 4);
}
export function simpleEnter(view: EditorView, path: string): boolean {
  if (view.state.readOnly || view.composing) return false;
  const configured = enterMode(), mode = configured === "smart" && view.state.selection.ranges.length > 1 ? "copy" : configured;
  const source = view.state.doc.toString(), unit = simpleIndent(source);
  view.dispatch(view.state.changeByRange(range => {
    const plan = smartEnter(source, range.from, range.to, path, unit, mode);
    return { changes: { from: plan.from, to: plan.to, insert: plan.text }, range: EditorSelection.cursor(plan.caret) };
  }), { userEvent: "input.type" });
  return true;
}
export function simpleTab(view: EditorView): boolean {
  if (view.state.readOnly) return false;
  if (view.state.selection.ranges.some(range => !range.empty)) return indentMore(view);
  const unit = simpleIndent(view.state.doc.toString());
  view.dispatch(view.state.changeByRange(range => {
    const line = view.state.doc.lineAt(range.head);
    const column = range.head - line.from;
    const text = unit === "\t" ? unit : " ".repeat(unit.length - column % unit.length);
    return { changes: { from: range.from, to: range.to, insert: text }, range: EditorSelection.cursor(range.from + text.length) };
  }), { userEvent: "input.indent" });
  return true;
}
export function simpleFoldRanges(source: string, markdown = false): { line: number; from: number; to: number }[] {
  const rows = source.split("\n"), stack: { line: number; indent: number; from: number }[] = [];
  let ranges: { line: number; from: number; to: number }[] = [];
  let offset = 0, last = -1;
  for (let line = 0; line <= rows.length; line++) {
    const row = rows[line], indent = row === undefined ? -1 : row.match(/^[ \t]*/)![0].replace(/\t/g, "    ").length;
    if (row !== undefined && !row.trim()) { offset += row.length + 1; continue; }
    while (stack.length && stack[stack.length - 1].indent >= indent) {
      const header = stack.pop()!;
      if (last > header.from) ranges.push({ line: header.line, from: header.from, to: last });
    }
    if (row !== undefined) { last = offset + row.length; stack.push({ line, indent, from: last }); offset = last + 1; }
  }
  if (markdown) {
    const headings: { line: number; level: number; from: number }[] = [], sections: typeof headings = [];
    let at = 0, fence = "", payload = "", previous: { line: number; from: number } | null = null;
    const starts: number[] = [], patchRows = new Set<number>(), patchFolds: typeof ranges = [];
    let patchStart = -1;
    function finishPatch(end: number) {
      if (patchStart < 0) return;
      for (let row = patchStart; row < end; row++) patchRows.add(row);
      for (const hunk of simplePatchHunks(rows, patchStart + 1, end)) {
        const endOf = (line: number) => starts[line] + rows[line].replace(/\r$/, "").length;
        patchFolds.push({ line: hunk.header, from: endOf(hunk.header), to: endOf(hunk.end) });
      }
      patchStart = -1;
    }
    rows.forEach((row, line) => {
      starts.push(at); const from = at + row.length; at = from + 1;
      const trimmed = row.trim();
      if (payload) { if (trimmed.includes(`:${payload}>`) && trimmed.includes("</")) { finishPatch(line); payload = ""; } previous = null; return; }
      if (fence) { if (trimmed.length >= fence.length && [...trimmed].every(char => char === fence[0])) { finishPatch(line); fence = ""; } previous = null; return; }
      const marker = row.match(/^ {0,3}(`{3,}|~{3,})/);
      if (marker) {
        fence = marker[1];
        if (/^(diff|patch)(?:\s|$)/.test(row.slice(marker[0].length).trim())) patchStart = line;
        previous = null; return;
      }
      const literal = row.match(/^ {0,3}<[\w.-]+:(file|copy|cut|exec|patch|entry|diagram|math|table)\b[^>]*>/);
      if (literal) { if (!trimmed.includes("</") && !trimmed.endsWith("/>")) {
        payload = literal[1]; if (payload === "patch") patchStart = line;
      } previous = null; return; }
      const heading = row.match(/^ {0,3}(#{1,6})(?:[ \t]+|$)/);
      if (heading) { headings.push({ line, level: heading[1].length, from }); previous = null; }
      else if (previous && /^ {0,3}(?:=+|-+)\s*$/.test(row)) { headings.push({ ...previous, level: trimmed[0] === "=" ? 1 : 2 }); previous = null; }
      else previous = trimmed && !/^(?: {4}|\t)/.test(row) ? { line, from } : null;
    });
    finishPatch(rows.length);
    ranges = ranges.filter(range => !patchRows.has(range.line)).concat(patchFolds);
    for (const heading of [...headings, { line: rows.length, level: 0, from: source.length }]) {
      while (sections.length && sections[sections.length - 1].level >= heading.level) {
        const top = sections.pop()!, to = heading.line < rows.length ? starts[heading.line] - 1 : source.length;
        if (to > top.from) { const old = ranges.findIndex(range => range.line === top.line); if (old >= 0) ranges.splice(old, 1); ranges.push({ line: top.line, from: top.from, to }); }
      }
      sections.push(heading);
    }
  }
  return ranges.sort((a, b) => a.from - b.from);
}
const foldCache = new WeakMap<EditorState["doc"], Map<number, { from: number; to: number }>>();
function localFold(state: EditorState, from: number, markdown: boolean) {
  let ranges = foldCache.get(state.doc);
  if (!ranges) { ranges = new Map(simpleFoldRanges(state.doc.toString(), markdown).map(range => [range.from, range])); foldCache.set(state.doc, ranges); }
  return ranges.get(state.doc.lineAt(from).to) ?? null;
}
import {mountRetainedEditor,type RetainedEditorMount} from "./EditorMounts";
const debugPositions=new WeakMap<Buffer,string>();
const editors = new WeakMap<Buffer, RetainedEditorMount&{ language: Compartment; prose: Compartment; completion:Compartment; address:Compartment; permission:Compartment; richAttached?: boolean; toggleBreakpoint?: (line: number) => void }>();
export const SIMPLE_EDITOR_ATTACHED = "hickory:simple-editor-attached";
export function editorForBuffer(buffer: Buffer) { return editors.get(buffer); }
export function openFind(buffer: Buffer) {
  if (openDesktopFind.get(buffer)?.()) return;
  const rust = currentRustSource(buffer);
  if (rust) openRustFind.get(buffer)?.();
  else {
    const view = editors.get(buffer)?.view;
    if (view) openSearchPanel(view);
  }
}
export function focusSourceEditor(buffer: Buffer) {
  const rust = currentRustSource(buffer);
  if (rust) rust.surface.input.focus({ preventScroll: true });
  else editors.get(buffer)?.view.focus();
}
export function releaseDesktopFocusAnchor(buffer: Buffer) {
  if (desktopSources.has(buffer) && document.activeElement instanceof HTMLElement) document.activeElement.blur();
}
export function sourceEditorPosition(buffer: Buffer) {
  if (desktopSources.has(buffer)) return utf16ToPosition(buffer.text, buffer.caretOffset);
  const rust = currentRustSource(buffer);
  if (rust) return rust.surface.position();
  const suspended = suspendedRustSources.get(buffer);
  if (suspended && rustSourceMatches(buffer, suspended)) return suspended.pane.surface.position();
  const view = editors.get(buffer)?.view;
  if (view) return utf16ToPosition(buffer.text, authoredOffset(view.state, view.state.selection.main.head));
}
export type SourceNavigationView = {
  sourceId: string;
  revision: number;
} & ({kind: "rust"; viewport: NonNullable<ReturnType<RustSurface["captureNavigationViewport"]>>}
  | {kind: "desktop"; viewport: DesktopViewport});

export function captureSourceNavigationView(buffer: Buffer): SourceNavigationView | undefined {
  const desktop = desktopSources.get(buffer)?.view;
  if (desktop) return { kind: "desktop", sourceId: buffer.sourceId, revision: buffer.sourceRevision, viewport: desktop };
  const viewport = currentRustSource(buffer)?.surface.captureNavigationViewport();
  if (viewport) return { kind: "rust", sourceId: buffer.sourceId, revision: buffer.sourceRevision, viewport };
}

const desktopHistoryCommands = new WeakMap<Buffer, (direction: -1 | 1) => void>();
export function onDesktopHistoryRequest(buffer: Buffer, callback: (direction: -1 | 1) => void) {
  desktopHistoryCommands.set(buffer, callback);
  return () => { if (desktopHistoryCommands.get(buffer) === callback) desktopHistoryCommands.delete(buffer); };
}

export function restoreSourceNavigationView(buffer: Buffer, saved: SourceNavigationView): boolean | Promise<boolean> {
  if (buffer.sourceId !== saved.sourceId || buffer.sourceRevision !== saved.revision) return false;
  if (saved.kind === "desktop") {
    const {anchor, caret} = saved.viewport;
    return desktopSources.get(buffer)?.reveal(anchor, caret, saved.viewport) ?? false;
  }
  return currentRustSource(buffer)?.surface.restoreNavigationViewport(saved.viewport) === true;
}

export function captureRustSourceSelection(buffer: Buffer) {
  const desktop = desktopSources.get(buffer), reading = desktop?.view;
  if (desktop && reading) {
    const { anchor, caret } = reading, interaction = desktop.interaction, revision = buffer.sourceRevision;
    return {
      from: Math.min(anchor, caret), to: Math.max(anchor, caret), head: caret,
      current: () => desktopSources.get(buffer) === desktop && !!desktop.view &&
        desktop.interaction === interaction && buffer.sourceRevision === revision,
    };
  }
  const pane = currentRustSource(buffer);
  if (!pane || pane.surface.isComposing()) return;
  const { surface } = pane;
  const { start, end, direction } = surface.selection();
  const interaction = surface.interaction;
  return {
    from: start, to: end, head: direction === "backward" ? start : end,
    current: () => {
      if (currentRustSource(buffer) !== pane || surface.isComposing() || surface.interaction !== interaction) return false;
      const selected = surface.selection();
      return selected.start === start && selected.end === end && selected.direction === direction;
    },
  };
}

export function rustSourceCanAcceptDraft(buffer: Buffer) {
  if (buffer.liveRoom) return false;
  const desktop = desktopSources.get(buffer);
  if (desktop) return !!desktop.view;
  const pane = activeRustSources.get(buffer);
  return !pane || currentRustSource(buffer) === pane && !pane.surface.isComposing();
}

export function hasDesktopSource(buffer: Buffer): boolean { return desktopSources.has(buffer); }

export function applyDesktopReviewedDraft(buffer: Buffer, patch: SourcePatch): Promise<boolean> | undefined {
  return desktopSources.get(buffer)?.apply(patch);
}

export function prepareDesktopReviewedDraft(buffer: Buffer, patch: SourcePatch): DesktopDraft | undefined {
  return desktopSources.get(buffer)?.prepareDraft(patch);
}

export function sourceEditorActivity(buffer: Buffer): { readonly interaction: number } | undefined {
  const desktop = desktopSources.get(buffer);
  if (desktop) return desktop;
  const active = currentRustSource(buffer);
  if (active) return active.surface;
  const suspended = suspendedRustSources.get(buffer);
  return suspended && rustSourceMatches(buffer, suspended) ? suspended.pane.surface : editors.get(buffer);
}
export function sourceSnippetContext(buffer: Buffer | undefined) {
  const rust = buffer && currentRustSource(buffer);
  if (rust) return { ...rust.surface.history(), snippet: false, snippetChoices: false };
  const view = buffer && editors.get(buffer)?.view;
  const menu = view && sourceSnippetMenuState(view);
  return {
    sourceUndo: !!view && !view.composing && undoDepth(view.state) > 0,
    sourceRedo: !!view && !view.composing && redoDepth(view.state) > 0,
    snippet: !!menu?.active,
    snippetChoices: !!menu?.choices,
  };
}
export function runEditorCommand(buffer: Buffer,command: MultiSelectionCommand|"tools"|"snippetNext"|"snippetPrevious"|"snippetChoices"|"snippetFinish"|"undo"|"redo"|"toggleLineComment"|EverydayCommand) {
  if (command === "tools" && openDesktopCompletion.get(buffer)?.()) return true;
  const desktop = desktopSources.get(buffer);
  if (desktop && (isLineCommand(command) || isSelectionCommand(command) || isMultiSelectionCommand(command) ||
      command === "toggleLineComment")) return desktop.sourceCommand(command);
  const rust = currentRustSource(buffer);
  if (rust) {
    if (command === "toggleLineComment") {
      if (buffer.readonly || buffer.saving || buffer.resourceDeleted || rust.surface.isComposing()) return false;
      rust.surface.input.focus({ preventScroll: true });
      return editRustLineComments(buffer, rust.surface, rust.surface.selection());
    }
    if (command === "tools") return inspectRustCaret.get(buffer)?.() ?? false;
    if (isMultiSelectionCommand(command)) {
      if (buffer.readonly || buffer.saving || buffer.resourceDeleted) return false;
      rust.surface.input.focus({ preventScroll: true });
      return command === "rectangle" ? rust.surface.selectRectangle() : rust.surface.addCursor(command === "cursorAbove" ? -1 : 1);
    }
    if (isLineCommand(command) || command === "expandSelection" || command === "shrinkSelection") {
      rust.surface.input.focus({ preventScroll: true });
      return rustEditorCommands.get(rust.surface)?.(command) ?? false;
    }
    return (command === "undo" || command === "redo") && !buffer.readonly && !buffer.resourceDeleted
      && !(buffer.liveRoom && buffer.saving) && rust.surface.replay(command === "undo");
  }
  const view=editors.get(buffer)?.view;if(!view)return false;view.focus();
  if(command==="undo")return !buffer.readonly&&undo(view);
  if(command==="redo")return !buffer.readonly&&redo(view);
  if(command==="tools")return startCompletion(view);
  if(command==="toggleLineComment")return editCodeMirrorLineComments(buffer, view);
  if (isLineCommand(command) || command === "expandSelection" || command === "shrinkSelection") {
    return runCodeMirrorEverydayCommand(buffer, view, command);
  }
  if(command==="snippetNext")return moveSourceSnippet(view,1);
  if(command==="snippetPrevious")return moveSourceSnippet(view,-1);
  if(command==="snippetChoices")return openSourceSnippetChoices(view);
  if(command==="snippetFinish")return finishSourceSnippet(view);
  if(command==="cursorBelow")return addCursorBelow(view);
  if(command==="cursorAbove")return addCursorAbove(view);
  const range=view.state.selection.main,doc=view.state.doc,anchor=doc.lineAt(range.anchor),head=doc.lineAt(range.head);
  const left=Math.min(range.anchor-anchor.from,range.head-head.from),right=Math.max(range.anchor-anchor.from,range.head-head.from),ranges=[];
  const column=(text:string,at:number)=>{at=Math.min(at,text.length);return at>0&&at<text.length&&/[\uD800-\uDBFF]/.test(text[at-1])&&/[\uDC00-\uDFFF]/.test(text[at])?at-1:at;};
  for(let number=Math.min(anchor.number,head.number);number<=Math.max(anchor.number,head.number);number++){const line=doc.line(number);ranges.push(EditorSelection.range(line.from+column(line.text,left),line.from+column(line.text,right)));}
  view.dispatch({selection:EditorSelection.create(ranges),scrollIntoView:true});return true;
}

function usesLiteratePresentation(buffer: Buffer): boolean {
  return Boolean(buffer.file.doc_id) || /\.(md|markdown)$/i.test(buffer.file.path);
}

export type SpecificationPassage = {
  id: string;
  anchor: { lines: [number, number] };
  status: "covered" | "uncovered" | "unknown";
};
type SpecificationMark = { id: string; first: number; last: number; status: SpecificationPassage["status"] };
const noSpecificationMarks: readonly SpecificationMark[] = [];
const setSpecificationMarks = StateEffect.define<readonly SpecificationMark[]>();
const specificationField = StateField.define<readonly SpecificationMark[]>({
  create: () => noSpecificationMarks,
  update(marks, tx) {
    if (tx.docChanged || authoredSource(tx.startState) !== authoredTransactionSource(tx)) return noSpecificationMarks;
    return tx.effects.find(effect => effect.is(setSpecificationMarks))?.value ?? marks;
  },
});
const specificationPriority = { covered: 0, unknown: 1, uncovered: 2 };

class SpecificationNumber extends GutterMarker {
  readonly elementClass: string;
  constructor(readonly status: SpecificationMark["status"]) {
    super();
    this.elementClass = `spec-line-number spec-line-${status}`;
  }
  eq(other: SpecificationNumber) { return this.status === other.status; }
}

const specificationNumbers = lineNumberMarkers.compute([specificationField], state => {
  const starts = new Map<number, SpecificationMark["status"]>();
  for (const { first, status } of state.field(specificationField)) {
    const prior = starts.get(first);
    if (!prior || specificationPriority[status] > specificationPriority[prior]) starts.set(first, status);
  }
  return RangeSet.of([...starts].map(([line, status]) => new SpecificationNumber(status).range(state.doc.line(line).from)), true);
});

function specificationWarmth(view: EditorView) {
  const marks = view.state.field(specificationField);
  if (!marks.length) return Decoration.none;
  const decorations = [];
  for (const { from, to } of view.visibleRanges) {
    const end = view.state.doc.lineAt(to).number;
    for (let number = view.state.doc.lineAt(from).number; number <= end; number++) {
      if (marks.some(mark => mark.first <= number && mark.last >= number)) {
        decorations.push(Decoration.line({ class: "spec-passage-warmth" }).range(view.state.doc.line(number).from));
      }
    }
  }
  return Decoration.set(decorations, true);
}

const specificationPaint = ViewPlugin.fromClass(class {
  decorations;
  constructor(view: EditorView) { this.decorations = specificationWarmth(view); }
  update({ view, startState, state, docChanged, viewportChanged }: import("@codemirror/view").ViewUpdate) {
    if (docChanged || viewportChanged || startState.field(specificationField) !== state.field(specificationField)) {
      this.decorations = specificationWarmth(view);
    }
  }
}, { decorations: value => value.decorations });

function locateSpecificationMarks(view: EditorView, passages: readonly SpecificationPassage[]) {
  if (!passages.length) return noSpecificationMarks;
  const source = authoredSource(view.state);
  const requested = new Set(passages.flatMap(({ anchor }) => anchor.lines));
  const positions = new Map<number, { first: number; last: number }>();
  let first = 0;
  for (let line = 1; first < source.length && positions.size < requested.size; line++) {
    const newline = source.indexOf("\n", first);
    const end = newline < 0 ? source.length : newline + 1;
    if (requested.has(line)) positions.set(line, {
      first: view.state.doc.lineAt(editorOffset(view.state, first)).number,
      last: view.state.doc.lineAt(Math.max(0, editorOffset(view.state, end) - 1)).number,
    });
    first = end;
  }
  return passages.flatMap(({ id, anchor, status }) => {
    const first = positions.get(anchor.lines[0])?.first;
    const last = positions.get(anchor.lines[1])?.last;
    return first !== undefined && last !== undefined ? [{ id, status, first, last }] : [];
  });
}

function WorkspaceDocument({ buffer, current, renderTools, authorship, specificationPassages, inspectSpecification }: {
  buffer: Buffer; current?: () => boolean; renderTools?: (view: EditorView) => React.ReactNode; authorship?: RecordedAuthorship;
  specificationPassages?: readonly SpecificationPassage[]; inspectSpecification?: (id: string, anchor: HTMLElement) => void;
  onNativeFocus?: () => void;
}) {
  const host = useRef<HTMLDivElement>(null);
  const [csvGrid, setCsvGrid] = useState<CsvGridModules | null>(null);
  const [csvFailed, setCsvFailed] = useState(false);
  const [railWidth, setRailWidth] = useState(24);
  const railDrag = useRef<{ pointer: number; x: number; width: number } | null>(null);
  const railSize = (grip: HTMLElement) => {
    const rail = grip.nextElementSibling;
    return {
      width: rail?.getBoundingClientRect().width || 24,
      maximum: rail ? Number.parseFloat(getComputedStyle(rail).getPropertyValue("--simple-rail-maximum")) || 24 : 24,
    };
  };
  const resizeRail = (width: number, maximum: number) => setRailWidth(Math.max(24, Math.min(maximum, width)));
  const endRailResize = (event: React.PointerEvent<HTMLDivElement>) => {
    if (railDrag.current?.pointer !== event.pointerId) return;
    railDrag.current = null;
    delete event.currentTarget.dataset.resizing;
  };
  const [csvGridSelected, setCsvGridSelected] = useState(false);
  const csv = /\.csv$/i.test(buffer.file.path);
  const tableSource = buffer.text;
  useEffect(() => { if (!csv) return; let cancelled = false;
    void loadCsvGrid().then(modules => { if (!cancelled) setCsvGrid(modules); }).catch(() => { if (!cancelled) setCsvFailed(true); });
    return () => { cancelled = true; };
  }, [csv]);
  useSyncExternalStore(buffer.subscribe, buffer.snapshot);
  const [view, setView] = useState<EditorView | null>(null);
  useAuthorshipPaint(view, authorship, buffer.text);
  const showingCsvGrid = csv && csvGridSelected && !!csvGrid && !!view;
  const [parserReady, setParserReady] = useState(hickLangReady);
  useEffect(() => {
    let cancelled = false;
    void loadHickLang().then(() => { if (!cancelled) setParserReady(true); }).catch(() => { /* Source remains readable when the parser is unavailable. */ });
    return () => { cancelled = true; };
  }, []);
  const language = languageFromPath(buffer.file.path);
  const literate = usesLiteratePresentation(buffer);
  const workspaceSource = !buffer.transient && buffer.startupWorkspace === undefined;
  const debuggable = workspaceSource && (literate || isDebuggable(language, buffer.file.path));
  const runnable = debuggable || workspaceSource && isRunOnlyScript(buffer.file.path);
  const breakpointSource = workspaceSource && (literate || supportsBreakpoints(language, buffer.file.path));
  const launchSettings = workspaceSource && !literate && isLaunchSettingsFile(buffer.file.path);
  const debug = useFollowingDebugSession(buffer.file.path,undefined,buffer,()=>!buffer.resourceDeleted&&(current?.()??true),{
    read:()=>{const file=buffer.file,text=buffer.text,namespace=buffer.namespace,revision=buffer.sourceRevision;return {uri:documentUri(file.path),workspace:namespace,namespace,identity:buffer,text,saved:!buffer.dirty&&!buffer.saving&&!buffer.resourceDeleted,current:()=>buffer.file===file&&buffer.sourceRevision===revision&&buffer.text===text&&buffer.namespace===namespace&&!buffer.resourceDeleted&&(current?.()??true)};},subscribe:buffer.subscribe
  }) ?? IDLE_SESSION;
  const debugRef = useRef(debug); debugRef.current = debug;
  const changed = buffer.dirty || observationSourceChanged(debug.reading, buffer.text);
  const frame=debug.frames.find(item=>item.id===debug.selectedFrame),frameHash=frame?.in_document&&debug.positionSourceBound!==false&&!(frame.source_reference&&frame.source_reference>0)?frame.source_hash:null;
  const [debugBinding,setDebugBinding]=useState<{source:string;hash:string;frame:number;current:()=>boolean;interaction:number}|null>(null);
  const sourceBound=!!debugBinding&&debugBinding.source===buffer.text&&debugBinding.hash===frameHash&&debugBinding.frame===debug.selectedFrame&&debugBinding.current();
  useEffect(()=>{if(debug.status!=="paused"||!frame||!frame.in_document||!frameHash||!/^[0-9a-f]{64}$/.test(frameHash))return;const captured=debug.captureFrame?.(frame.id);if(!captured)return;
    const source=buffer.text,interaction=editorForBuffer(buffer)?.interaction??0;let retired=false;
    for(const character of source)if(character.length===1&&character.charCodeAt(0)>=0xD800&&character.charCodeAt(0)<=0xDFFF)return;
    void crypto.subtle.digest("SHA-256",new TextEncoder().encode(source)).then(bytes=>{const hash=[...new Uint8Array(bytes)].map(byte=>byte.toString(16).padStart(2,"0")).join("");if(!retired&&buffer.text===source&&captured.current()&&hash===frameHash)setDebugBinding({source,hash,frame:frame.id,current:captured.current,interaction});}).catch(()=>{});return()=>{retired=true;};
  },[buffer,buffer.text,debug.status,debug.threadStop,debug.selectedThread,debug.selectedFrame,frameHash,debug.captureFrame]);
  const positionLine=frame?.in_document?frame.line:null;
  const positionCurrent=!changed&&sourceBound&&typeof positionLine==="number"&&Number.isInteger(positionLine)&&positionLine>=0&&(!view||positionLine<view.state.doc.lines);
  const [debugNotice, setDebugNotice] = useState("");
  const session = useSimpleLanguage(buffer);
  const workspaceLanguages = useHasWorkspaceLanguages();
  const [semanticResult, setSemanticResult] = useState<{ source: string; anchor: number; head: number; ticket: number; message: string; locations: SemanticLocation[] } | null>(null);
  const semanticTicket = useRef(0);
  function semanticOrigin(view: EditorView, ticket: number, source: string, anchor: number, head: number) {
    const {file, namespace, sourceRevision} = buffer;
    const owner = editorForBuffer(buffer), mount = owner?.mount;
    return () => semanticTicket.current === ticket && view.dom.isConnected && !!owner && owner.view === view
      && editorForBuffer(buffer) === owner && owner.mount === mount
      && buffer.file === file && buffer.namespace === namespace && buffer.sourceRevision === sourceRevision
      && !buffer.resourceDeleted && authoredSource(view.state) === source
      && view.state.selection.main.anchor === anchor && view.state.selection.main.head === head;
  }
  const [, refreshSemanticSelection] = useState(0);
  useEffect(() => {
    if (!view) return;
    const query = async (kind: SemanticQuery, text = "") => {
      const id = ++semanticTicket.current, client = session.client, source = authoredSource(view.state);
      const { anchor, head } = view.state.selection.main;
      const current = semanticOrigin(view, id, source, anchor, head);
      const result = { source, anchor, head, ticket: id, message: "Searching…", locations: [] as SemanticLocation[] };
      setSemanticResult(result);
      if (!client || !session.ready) { setSemanticResult({ ...result, message: "Language services unavailable. Install a server for this workspace, then retry." }); return; }
      try {
        const locations = await querySemanticLocations(client, session.uri, utf16ToPosition(source, authoredOffset(view.state,head)), kind, text, current);
        if (current()) setSemanticResult({ ...result, locations, message: locations.length ? `${locations.length} locations` : "No results. The provider may still be indexing or may not support this query. Retry or choose another symbol." });
      } catch (error) { if (current()) setSemanticResult({ ...result, message: `${String(error)}. Retry language services.` }); }
    };
    semanticCommands.set(buffer, (kind, text) => { void query(kind, text); });
    return () => { semanticTicket.current++; semanticCommands.delete(buffer); };
  }, [buffer, view, session.client, session.uri, session.ready]);
  useEffect(() => {
    if (!view) return;
    const compartment = new Compartment();
    view.dispatch({ effects: StateEffect.appendConfig.of(compartment.of(EditorView.updateListener.of(update => {
      if (update.docChanged || update.selectionSet) { semanticTicket.current++; refreshSemanticSelection(value => value + 1); }
    }))) });
    return () => { view.dispatch({ effects: compartment.reconfigure([]) }); };
  }, [view]);
  const [capabilities, refreshCapabilities] = useState(0);
  useEffect(() => session.client?.onServerCapabilities(() => refreshCapabilities(value => value + 1)), [session.client]);
  useLayoutEffect(() => {
    let cached = editors.get(buffer);
    if (!cached) {
      const language = new Compartment(), prose = new Compartment(), completion=new Compartment(), address=new Compartment(), permission=new Compartment();
      const view = new EditorView({ dispatchTransactions:dispatchSourceSnippetTransactions,state: EditorState.create({ doc: buffer.text, ...(buffer.recoveryView?{selection:EditorSelection.single(editorOffsetIn(buffer.text,buffer.recoveryView.selection.anchor),editorOffsetIn(buffer.text,buffer.recoveryView.selection.head))}:{}), extensions: [
        sourceText(buffer.text), ...(literate ? [markdownTypography()] : []), sourceDelimiterPairs(() => buffer.file.path), specificationField, specificationNumbers, specificationPaint, history(), EditorView.domEventHandlers({paste:(event,view)=>{const text=event.clipboardData?.getData('text/plain');if(!text||view.state.readOnly||view.composing)return false;event.preventDefault();view.dispatch(authoredInsert(view.state,text));return true;}}), sourceSnippets({writable:()=>!buffer.readonly&&!buffer.saving,notice:value=>buffer.setCompletionNotice(value)}), layoutEditorGutters.of(false), gutterIconLayout, indentUnit.of(simpleIndent(buffer.text)), EditorState.tabSize.of(4), drawSelection(), EditorState.allowMultipleSelections.of(true), rectangularSelection(), crosshairCursor(), lineNumbers({ domEventHandlers: { mousedown: (editor, block, event) => {
          const line = breakpointLine(editor.state, editor.state.doc.lineAt(block.from).number - 1);
          if (line === null) return false;
          event.preventDefault(); editors.get(buffer)?.toggleBreakpoint?.(line); return true;
        } } }), codeFolding(), foldGutter({ openText: "−", closedText: "+" }), search({ top: true, literal: true }),
        EditorState.transactionExtender.of(tr => {
          const query = tr.effects.find(effect => effect.is(setSearchQuery))?.value as SearchQuery | undefined;
          return query && !query.literal ? { effects: setSearchQuery.of(new SearchQuery({ ...query, literal: true })) } : null;
        }),
        foldService.of((state, from) => localFold(state, from, usesLiteratePresentation(buffer))), EditorView.lineWrapping, language.of([]), prose.of([]), completion.of(completions({})),
        keymap.of([...wordNavigationKeys, ...browserEverydayKeys(buffer), { key: "Enter", run: view => simpleEnter(view, buffer.file.path) }, { key: "Tab", run: simpleTab, shift: indentLess }, { key: "Ctrl-Space", run: startCompletion }, ...searchKeymap, ...foldKeymap, ...completionKeymap, ...defaultKeymap, ...historyKeymap]),
        permission.of([EditorState.readOnly.of(buffer.readonly), EditorView.editable.of(!buffer.readonly)]),
        // Rich widgets also dispatch transactions. A recorded or provisional
        // source can only receive the exact text held by its buffer.
        EditorState.transactionFilter.of(transaction => transaction.docChanged && buffer.readonly
          && (buffer.transient || buffer.startupWorkspace !== undefined || buffer.reviewedDraftPending)
          && authoredSource(transaction.state) !== buffer.text ? [] : transaction),
        address.of(EditorView.contentAttributes.of({ "aria-label": buffer.file.path, tabindex: "0" })),
        EditorView.updateListener.of(update => {
          const expansion = browserExpansions.get(update.view);
          if (update.docChanged || authoredSource(update.startState) !== authoredSource(update.state) || update.view.composing) expansion?.clear();
          else if (update.selectionSet) expansion?.observe(update.state.selection);
          if (update.focusChanged && !update.view.hasFocus) pendingBrowserExpansion.delete(update.view);
          if(update.selectionSet){const held=editors.get(buffer);if(held)held.interaction++;}
          if (update.selectionSet || update.docChanged) {
            const caret = authoredOffset(update.state, update.state.selection.main.head);
            if (caret !== buffer.caretOffset) { buffer.caretOffset = caret; buffer.publish(); }
          }
          if (update.docChanged||authoredSource(update.startState)!==authoredSource(update.state)) buffer.edit(authoredSource(update.state));
        }),
        EditorView.theme({ "&": { height: "100%" }, ".cm-scroller": { overflow: "auto" } }),
      ] }) });
      buffer.caretOffset = authoredOffset(view.state, view.state.selection.main.head); buffer.publish();
      cached = { view, language, prose, completion, address,permission,interaction:0 }; editors.set(buffer, cached);view.scrollDOM.addEventListener("scroll",()=>{const held=editors.get(buffer);if(held)held.interaction++;}); window.dispatchEvent(new Event(SIMPLE_EDITOR_ATTACHED));
    }
    cached.toggleBreakpoint = line => { if (!buffer.transient) debugRef.current.toggleBreakpoint(line); };
    if(!host.current)return;
    const held=cached,release=mountRetainedEditor(buffer,held,host.current,()=>editors.get(buffer)===held);
    window.dispatchEvent(new Event(SIMPLE_EDITOR_ATTACHED));
    if(buffer.recoveryView){const saved=buffer.recoveryView,interaction=held.interaction,revision=buffer.sourceRevision;buffer.recoveryView=undefined;requestAnimationFrame(()=>{if(editors.get(buffer)===held&&held.interaction===interaction&&buffer.sourceRevision===revision){held.view.scrollDOM.scrollLeft=saved.scroll_x;held.view.scrollDOM.scrollTop=saved.scroll_y;}});}
    setView(cached.view);
    return release;
  }, [buffer]);
  useLayoutEffect(() => {
    const cached = editors.get(buffer);
    if (!cached) return;
    const view = cached.view;
    if (!view.composing && !buffer.dirty && authoredSource(view.state) !== buffer.text) {
      view.dispatch({...authoredReplacement(view.state, buffer.text), annotations:Transaction.addToHistory.of(false)});
    }
    // A resource rename keeps this editor mounted and updates its accessible address.
    if (view.contentDOM.getAttribute("aria-label") !== buffer.file.path) {
      view.dispatch({effects:cached.address.reconfigure(EditorView.contentAttributes.of({ "aria-label": buffer.file.path, tabindex: "0" }))});
    }
    if (view.state.readOnly !== buffer.readonly) {
      view.dispatch({effects:cached.permission.reconfigure([EditorState.readOnly.of(buffer.readonly), EditorView.editable.of(!buffer.readonly)])});
    }
  }, [buffer, buffer.file.path, buffer.readonly, buffer.text]);
  useEffect(() => {
    if (!parserReady || !/\.(md|markdown)$/i.test(buffer.file.path) || buffer.text.length > 200_000) return;
    let cancelled = false;
    void Promise.all([import("../editor/markdownStyling"), import("../editor/taskList")]).then(([{ markdownStyling }, { taskCheckboxes }]) => {
      const cached = editors.get(buffer);
      if (!cancelled && cached && !cached.richAttached) cached.view.dispatch({ effects: [cached.prose.reconfigure([markdownStyling(), taskCheckboxes()]), cached.view.scrollSnapshot()] });
    }).catch(() => { /* Readable source remains available if styling cannot load. */ });
    return () => { cancelled = true; };
  }, [buffer, parserReady]);
  useEffect(() => {
    const cached = editors.get(buffer);
    if (!cached || !session.client || !session.ready) return;
    const { view, language,completion } = cached;
    let providerCurrent = true;
    const privateDraft = session.uri.startsWith("hick-draft:///");
    const writable = () => !buffer.readonly && !buffer.saving && !buffer.resourceDeleted && (!buffer.transient || privateDraft);
    const positionAt = (offset: number, editor: EditorView) => utf16ToPosition(authoredSource(editor.state), authoredOffset(editor.state,offset));
    const offsetAt = (position: { line: number; character: number }, editor: EditorView) => editorOffset(editor.state,positionToUtf16(authoredSource(editor.state), position));
    view.dispatch({ effects: [language.reconfigure([
      ...lspSupport({ client: session.client, uri: session.uri, positionAt,
        onReferences: locations => {
          if (!providerCurrent) return;
          const { anchor, head } = view.state.selection.main;
          setSemanticResult({ source: authoredSource(view.state), anchor, head, ticket: ++semanticTicket.current, message: `${locations.length} locations`, locations: semanticLocations(locations) });
        },
        navigationIntent: editor => {
          const {anchor, head} = editor.state.selection.main;
          const current = semanticOrigin(editor, ++semanticTicket.current, authoredSource(editor.state), anchor, head);
          return () => providerCurrent && current();
        },
        onNavigate: (target, originCurrent) => { if (!providerCurrent || !originCurrent?.()) return; if (sameDocumentUri(target.uri, session.uri)) {
          const anchor = offsetAt(target.range.start, view);
          view.dispatch({ selection: { anchor }, effects: EditorView.scrollIntoView(anchor, { y: "center" }) });
        } else if (!privateDraft) {
          const path = semanticPath(target.uri);
          if (path) openProviderLocation(path, target.range.start.line + 1, target.range.start.character, originCurrent);
          else { const { anchor, head } = view.state.selection.main; setSemanticResult({ source: authoredSource(view.state), anchor, head, ticket: ++semanticTicket.current, message: "Provider target is outside authored workspace files.", locations: [target] }); }
        } } }),
      ...lspFeatures({ client: session.client, uri: session.uri, positionAt, offsetAt, inlayHints: true }),
    ]),completion.reconfigure(!buffer.readonly ? completions({ lsp: { client: session.client, uri: session.uri,transformPrograms:supportedSnippetTransformPrograms,
        positionAt: (offset, state) => utf16ToPosition(authoredSource(state), authoredOffset(state,offset)) },
        lspItem:(item,context)=>sourceCompletion(item,context,{uri:session.uri,current:()=>providerCurrent,writable,
          resolve:async original=>{
            const client=session.client!,uri=session.uri,source=authoredSource(view.state),doc=view.state.doc,selection=view.state.selection,revision=buffer.sourceRevision,file=buffer.file,path=file.path,namespace=buffer.namespace,intent=readSourceEditorIntent(view.state),job=readCompletionAcceptance(view)?.job;
            const current=()=>providerCurrent&&buffer.namespace===namespace&&buffer.file===file&&buffer.file.path===path&&buffer.sourceRevision===revision&&writable()&&view.dom.isConnected&&view.state.doc===doc&&view.state.selection.eq(selection)&&readSourceEditorIntent(view.state)===intent&&(!job||readCompletionAcceptance(view)?.job===job&&readCompletionAcceptance(view)?.phase==='resolving');
            return await resolveSnippetCompletion(original,{source,from:authoredOffset(view.state,selection.main.from),to:authoredOffset(view.state,selection.main.to),current,request:async item=>await client.request("completionItem/resolve",{...item,textDocument:{uri}}) as import("../lsp/client").CompletionItem});
          },
          group:{
            query:(offset,source)=>session.client!.completion(session.uri,utf16ToPosition(source,offset),{triggerKind:1},supportedSnippetTransformPrograms),
            resolve:item=>session.client!.resolveCompletion(item),
          },
          notice:text=>buffer.setCompletionNotice(text)}) }) : completions({}))] });
    return () => { providerCurrent = false; view.dispatch({ effects: [language.reconfigure([]),completion.reconfigure(completions({}))] }); };
  }, [buffer, buffer.readonly, session.client, session.uri, session.ready, capabilities]);
  useEffect(() => {
    const cached = editors.get(buffer);
    if (!cached || !session.client || !session.ready) return;
    cached.view.dispatch({ effects: setLspDiagnostics.of(diagnosticRanges(session.diagnostics.filter(diagnostic => (diagnosticBoundSource(diagnostic) ?? session.diagnosticSource) === buffer.text),
      position => editorOffset(cached.view.state,positionToUtf16(authoredSource(cached.view.state), position)))) });
  }, [buffer, session.client, session.ready, session.diagnostics, session.diagnosticSource, buffer.text, capabilities]);
  // Attach debugger state to the existing editor. Callbacks read the current
  // session so tab moves and incoming DAP events cannot retain obsolete verbs.
  useEffect(() => {
    if (!view || !breakpointSource || literate && !parserReady) return;
    const compartment = new Compartment();
    view.dispatch({ effects: StateEffect.appendConfig.of(compartment.of(debugEditor({ language: literate ? undefined : language,
      lineNumbers: false, numberBreakpoints: true,
      onToggleBreakpoint: line => debugRef.current.toggleBreakpoint(line),
      onSelectFrame: id => debugRef.current.selectFrame(id),
      onEvaluate: expression => debugRef.current.query(expression),
      evaluationOwner: () => debugRef.current.reading,
      onAddWatch: expression => debugRef.current.addWatch(expression),
      onSetBreakpointCondition: (line, patch) => debugRef.current.setBreakpointCondition(line, patch),
    }))) });
    return () => { view.dispatch({ effects: compartment.reconfigure([]) }); };
  }, [view, breakpointSource, language, literate, parserReady]);
  useEffect(() => {
    if (!view || !breakpointSource || literate && !parserReady) return;
    const reading = terminalReadings.get(buffer);
    if (reading?.revision === buffer.sourceRevision) {
      view.dispatch({ effects: setRunOutput.of({ text: reading.text, program: reading.program, launchAt: reading.at }) });
    }
    view.dispatch({ effects: debugStateEffects(!positionCurrent ? { ...debug, pausedLine: null, variables: [], frames: [], watches: [] } : {...debug,pausedLine:positionLine}) });
    if(debug.status==="starting"||debug.status==="running")debugPositions.delete(buffer);
    if (positionCurrent&&positionLine!==null&&positionLine!==undefined) {
      const key=JSON.stringify([debug.observationScope?.run??null,debug.threadStop??null,debug.selectedThread??null,debug.selectedFrame,positionLine]);
      if(debugPositions.get(buffer)!==key){debugPositions.set(buffer,key);if(debugBinding?.interaction===editorForBuffer(buffer)?.interaction){const line=view.state.doc.line(positionLine+1);view.dispatch({effects:EditorView.scrollIntoView(line.from,{y:"nearest"})});}}
    }
  }, [view, breakpointSource, debug, changed,positionCurrent,positionLine,debugBinding, literate, parserReady]);
  useEffect(() => {
    if (!view || editors.get(buffer)?.view !== view || !view.dom.isConnected) return;
    const reveal = () => {
      const position = claimRevealPosition(buffer.file.path,authoredSource(view.state)); if (!position) return;
      if (position.restoreView) {
        void Promise.resolve(position.restoreView()).then(restored => { if (restored) position.onRevealed?.(); });
        return;
      }
      if (position.character === undefined) { revealLine(view, position.line - 1); position.onRevealed?.(); return; }
      if (position.line > view.state.doc.lines || position.character > view.state.doc.line(position.line).length) { setDebugNotice("Location no longer fits this source. Query again."); return; }
      const anchor = view.state.doc.line(position.line).from + position.character;
      const end = position.selectionEnd;
      const endLine = end && end.line <= view.state.doc.lines ? view.state.doc.line(end.line) : undefined;
      const head = end && endLine && end.character <= endLine.length ? endLine.from + end.character : anchor;
      view.dispatch({ selection: { anchor, head: Math.max(anchor, head) }, effects: EditorView.scrollIntoView(anchor, { y: "center" }) }); view.focus();
      position.onRevealed?.();
    };
    reveal(); return onRevealLine(path => { if (path === buffer.file.path) reveal(); });
  }, [view, buffer]);
  const start = async (program?: string, choose = false, at?: number, mode?: LaunchMode, anchor?: HTMLElement, profileId?: string) => {
    if(buffer.resourceDeleted){setDebugNotice("This retained source was deleted. Its existing debugger still addresses the captured launch; save a copy before starting a new session.");return;}
    if (buffer.dirty || buffer.saving) { setDebugNotice("Save this file before launching so the program uses the text shown here."); return; }
    setDebugNotice("");
    const source = buffer.text, revision = buffer.sourceRevision, target = literate ? program : undefined;
    await launchWithProfiles({ uri: documentUri(buffer.file.path), program: target, ...(literate ? { expected_document: source } : { expected_source: source }) },
      profile => {
        terminalReadings.delete(buffer);
        view?.dispatch({ effects: setRunOutput.of(null) });
        debugRef.current.start(target, {}, undefined, profile);
      },
      { choose, mode, anchor, profileId, origin: launchSettings ? buffer.file.path : undefined, preferProgram: true, isCurrent: () => !!view?.dom.isConnected && buffer.sourceRevision === revision && buffer.text === source && !buffer.resourceDeleted && !buffer.dirty && !buffer.saving,
        onRun: id => {
          if (!literate || !target || at === undefined || !/^term-[0-9a-f]{32}$/.test(id)) return;
          const reading = { id, at, program: target, revision, text: "" };
          terminalReadings.set(buffer, reading);
          async function read() {
            const active = () => terminalReadings.get(buffer) === reading && buffer.sourceRevision === revision && !buffer.resourceDeleted;
            for (let attempt = 0; attempt < 120 && active(); attempt++) {
              try {
                const page = await request<{ session: string; bytes: number[]; output_done?: boolean }>("GET",
                  `/api/terminals/${id}/output?view=screen&offset=0&limit=16384`);
                if (!active() || page.session !== id || page.bytes.length > 16384) return;
                const text = new TextDecoder().decode(Uint8Array.from(page.bytes));
                if (reading.text !== text) {
                  reading.text = text;
                  const editor = editors.get(buffer)?.view;
                  editor?.dispatch({ effects: setRunOutput.of({ text, program: reading.program, launchAt: reading.at }) });
                }
                if (page.output_done === true) return;
              } catch { return; }
              await new Promise(resolve => setTimeout(resolve, 500));
            }
          }
          void read();
        } });
  };
  const [profileLines, setProfileLines] = useState<{
    path: string; source: string; revision: number; rows: Awaited<ReturnType<typeof readLaunchProfileLines>>;
  } | null>(null);
  useEffect(() => {
    if (!launchSettings || buffer.dirty || buffer.saving || buffer.resourceDeleted) return;
    const path = buffer.file.path, source = buffer.text, revision = buffer.sourceRevision;
    // Launch metadata arrives independently of the editor.
    let current = true;
    void readLaunchProfileLines({uri: documentUri(path), expected_source: source}, path, source)
      .then(rows => { if (current) setProfileLines({path, source, revision, rows}); })
      .catch(() => { if (current) setProfileLines(null); });
    return () => { current = false; };
  }, [buffer, buffer.file.path, buffer.text, buffer.sourceRevision, buffer.dirty, buffer.saving, buffer.resourceDeleted, launchSettings]);
  const canLaunch = ["idle", "finished", "failed"].includes(debug.status);
  // Reuse the guarded picker and retain its debugger on the settings editor.
  const settingsActions = launchSettings && canLaunch ? [{
    at: 0,
    label: `Launch profiles for ${buffer.file.path.split("/").at(-1)}`,
    glyph: "▷",
    run: (anchor?: HTMLElement) => { void start(undefined, true, undefined, undefined, anchor); },
  }] : [];
  const matchingProfileLines = view && launchSettings && canLaunch && !buffer.dirty && !buffer.saving && !buffer.resourceDeleted
    && profileLines?.path === buffer.file.path && profileLines.source === buffer.text && profileLines.revision === buffer.sourceRevision
    && authoredSource(view.state) === profileLines.source ? profileLines.rows : [];
  const profileLineActions = view ? matchingProfileLines.map(row => ({
    at: view.state.doc.lineAt(row.at).from,
    label: `${row.mode === "run" ? "Run" : "Debug"} profile ${row.name}`,
    glyph: row.mode === "run" ? "▶" : "▷",
    run: (anchor?: HTMLElement) => { void start(undefined, false, undefined, row.mode, anchor, row.id); },
  })) : [];
  const sourceTestActions=useSourceTestLineActions(buffer,view);
  const buildProblemActions=useBuildProblemLineActions(buffer,view);
  const coverageActions=useCoverageLineActions(buffer,view);
  const specificationMarks = useMemo(() => view && specificationPassages && !buffer.dirty && authoredSource(view.state) === buffer.text
    ? locateSpecificationMarks(view, specificationPassages) : noSpecificationMarks,
    [view, specificationPassages, buffer, buffer.sourceRevision, buffer.dirty]);
  useLayoutEffect(() => {
    if (view && view.state.field(specificationField) !== specificationMarks) {
      view.dispatch({ effects: setSpecificationMarks.of(specificationMarks), annotations: Transaction.addToHistory.of(false) });
    }
  }, [view, specificationMarks]);
  const specificationActions = [];
  if (view && inspectSpecification) {
    const byLine = new Map<number, SpecificationMark>();
    for (const mark of specificationMarks) {
      const existing = byLine.get(mark.first);
      if (!existing || specificationPriority[mark.status] > specificationPriority[existing.status]) byLine.set(mark.first, mark);
    }
    for (const mark of byLine.values()) {
      specificationActions.push({
        at: view.state.doc.line(mark.first).from,
        glyph: mark.status === "uncovered" ? "!" : mark.status === "unknown" ? "?" : "✓",
        label: `Inspect specification evidence, ${mark.status}, line ${mark.first}`,
        run: (icon?: HTMLElement) => {
          if (!icon || buffer.dirty || !current?.() || view.state.field(specificationField) !== specificationMarks) return;
          const row = icon.closest<HTMLElement>(".cm-debug-rail__group");
          const offset = row?.dataset.sourceOffset;
          const overflow = offset && row?.parentElement?.querySelector<HTMLElement>(
            `.cm-gutter-more[data-source-offset="${offset}"]`,
          );
          // The overflow grid can hide the chosen icon before React receives its click.
          const fromOverflow = overflow && (icon.tabIndex < 0 || overflow.getAttribute("aria-expanded") === "true");
          inspectSpecification(mark.id, fromOverflow ? overflow : icon);
        },
      });
    }
  }
  const gitComparison=useGitEditorComparison(buffer,view);
  const authoring = useElementAuthoring(buffer, view, parserReady, current);
  const semanticCurrent = !!view && !!semanticResult && semanticResult.ticket === semanticTicket.current && semanticResult.source === buffer.text && semanticResult.anchor === view.state.selection.main.anchor && semanticResult.head === view.state.selection.main.head;
  return <div className="document-body">
    {gitComparison.panel}
    {semanticResult && <SemanticLocationsPanel key={semanticResult.ticket} message={semanticResult.message} current={semanticCurrent}
      locations={semanticResult.locations} close={() => { semanticTicket.current++; setSemanticResult(null); view?.focus(); }}
      open={(location, path) => {
        if (!view) return;
        const originCurrent = semanticOrigin(view, semanticResult.ticket, semanticResult.source, semanticResult.anchor, semanticResult.head);
        if (!originCurrent()) return;
        if (!workspaceLanguages && sameDocumentUri(location.uri, session.uri)) {
          const anchor = positionToUtf16(buffer.text, location.range.start);
          view.dispatch({ selection: { anchor }, effects: EditorView.scrollIntoView(anchor, { y: "center" }) }); view.focus();
        } else {
          openProviderLocation(path, location.range.start.line + 1, location.range.start.character, originCurrent, semanticLocationName(location));
        }
        setSemanticResult(null);
      }} />}
    {csv && <button type="button" className="simple-source-toggle" disabled={!csvGrid || !view} title={!csvGrid ? (csvFailed ? "The table grid is unavailable. Reload to retry it." : "The table grid is loading.") : !view ? "Wait for the source editor to open." : csvFailed ? "Table grid unavailable. Keep editing source or reload to retry the grid." : !csvGrid ? "Loading the table grid" : undefined} onClick={() => setCsvGridSelected(value => !value)}>{showingCsvGrid ? "Edit source text" : "Edit table as grid"}</button>}
    {showingCsvGrid && csvGrid && view && <CsvGrid modules={csvGrid} embeddedControls="bounded" source={buffer.text} chooseFormulaLanguage header delimiter="," sourceCurrent={() => !buffer.readonly && authoredSource(view.state) === tableSource && buffer.text === tableSource}
      onChange={buffer.readonly ? undefined : text => { if (!buffer.readonly && buffer.text === tableSource && authoredSource(view.state) === tableSource) view.dispatch({ ...authoredChanges(view.state,[{from:0,to:authoredSource(view.state).length,insert:text}]), userEvent: "input.table" }); }} />}
    <div className="editor-row" style={{ ...(showingCsvGrid ? { display: "none" } : {}), "--simple-rail-width": `${railWidth}px` } as React.CSSProperties}><div ref={host} className="editor-host editor-cm-host" />{!buffer.transient && <Minimap buffer={buffer} specificationMarks={specificationMarks} />}
      <div className="simple-rail-resize workspace-resize-grip" role="separator" aria-label="Resize right gutter" aria-orientation="vertical" tabIndex={0}
        onKeyDown={event => {
          if (event.key !== "ArrowLeft" && event.key !== "ArrowRight") return;
          event.preventDefault();
          const { width, maximum } = railSize(event.currentTarget);
          resizeRail(width + (event.key === "ArrowLeft" ? 22 : -22), maximum);
        }}
        onPointerDown={event => {
          if (event.button !== 0 || railDrag.current) return;
          event.preventDefault();
          railDrag.current = { pointer: event.pointerId, x: event.clientX, width: railSize(event.currentTarget).width };
          event.currentTarget.setPointerCapture(event.pointerId);
          event.currentTarget.dataset.resizing = "true";
        }}
        onPointerMove={event => {
          const drag = railDrag.current;
          if (drag?.pointer === event.pointerId) resizeRail(drag.width + drag.x - event.clientX, railSize(event.currentTarget).maximum);
        }}
        onLostPointerCapture={endRailResize} onPointerUp={endRailResize} onPointerCancel={endRailResize} />
      <DebugLaunchRail actions={[...authoring.actions,...settingsActions,...profileLineActions,...buildProblemActions,...sourceTestActions,...coverageActions,...specificationActions,...gitComparison.actions]} view={view} plainPath={runnable && !literate ? buffer.file.path : undefined} enabled={canLaunch} onStart={debuggable && (!literate || parserReady) ? (program, at) => start(program, false, at, "debug") : undefined}
        onRun={runnable && (!literate || parserReady) ? (program, at) => start(program, false, at, "run") : undefined}
        onProfiles={runnable && (!literate || parserReady) ? (program, at) => start(program, true, at) : undefined} />
    </div>
    {(debuggable || (breakpointSource || launchSettings) && debug.status !== "idle") && view && (!literate || parserReady) && <DebugStrip editorView={view} pausedLine={positionCurrent?positionLine:null}
      status={debug.status} program={debug.program} message={debug.message} offerInstall={debug.offerInstall}
      onInstall={offer => api.installTool(offer.kind, offer.language).then(() => undefined)}
      variableRoots={debug.variableRoots} editVariable={debug.editVariable} setExpression={debug.setExpression} variableEditPending={debug.variableEditPending} valueNode={debug.valueNode} valueHistory={debug.valueHistory} valueNotice={debug.valueNotice} expandValue={debug.expandValue} collapseValue={debug.collapseValue} closeValues={debug.closeValues} refreshState={debug.refreshState} positionSourceBound={debug.positionSourceBound} sourceTestIntent={debug.sourceTestIntent} sourceTest={debug.sourceTest} releaseSourceTest={debug.releaseSourceTest} launchNotices={debug.launchNotices} breakpointNotice={debug.breakpointNotice} breakpointIntentions={debug.breakpointIntentions} modules={debug.modules} disassembly={debug.disassembly} exceptionInfo={debug.exceptionInfo} functionBreakpoints={debug.functionBreakpoints} smartStep={debug.smartStep} onRunTo={debug.runTo} onJumpTo={debug.jumpTo} variables={debug.variables} threads={debug.threads} selectedThread={debug.selectedThread} threadStop={debug.threadStop} threadPending={debug.threadPending} threadSelecting={debug.threadSelecting} threadMessage={debug.threadMessage} frameVariablesPending={debug.frameVariablesPending} frameVariablesMessage={debug.frameVariablesMessage} stackMessage={debug.stackMessage} historicalFrames={debug.historicalFrames} observationScope={debug.observationScope} readThreads={debug.readThreads} selectThread={debug.selectThread}
      adapterSource={debug.adapterSource} readAdapterSource={debug.readAdapterSource}
      capabilities={debug.capabilities} frames={debug.frames} selectedFrame={debug.selectedFrame}
      watches={debug.watches} exitCode={debug.exitCode} buildOutput={debug.buildOutput}
      onSelectFrame={id => {debug.selectFrame(id);const captured=debug.captureFrame?.(id);if(!captured){setDebugNotice("Debugger frame changed; select it again from the current stack.");return;}const frame=captured.frame;if((frame.source_reference??0)>0){debug.readAdapterSource?.(id);return;}const path=frame.in_document?buffer.file.path:frame.source,line=frame.in_document?frame.line:frame.source_line;if(path)openCapturedLocation(path,line==null?null:line+1,frame.source_hash??null,captured.current,frame.source_reference);}}
      onStep={debug.step} onJumpHere={() => debug.jumpTo(view.state.doc.lineAt(view.state.selection.main.head).number - 1)}
      onStart={debuggable || launchSettings ? () => start(debug.program ?? undefined, launchSettings) : undefined} onStop={debug.stop} onRestart={debug.restart} breakpointMute={debug.breakpointMute} onPause={debug.pause} pausePending={debug.pausePending} onAddWatch={() => { const expression = window.prompt("Expression to watch"); if (expression) debug.addWatch(expression); }}
      exceptionFilters={debug.exceptionFilters} exceptionFiltersPending={debug.exceptionFiltersPending} exceptionFilterFailure={debug.exceptionFilterFailure} exceptionConditions={debug.exceptionConditions} query={debug.query} completeExpression={debug.completeExpression} onToggleExceptionFilter={debug.toggleExceptionFilter} onRemoveWatch={debug.removeWatch} />}
    {debugNotice && <div role="alert" className="notice">{debugNotice}</div>}
    {authoring.dialog}
    {view && renderTools?.(view)}
    {buffer.error && <div role="alert" className="notice">{buffer.error}</div>}
  </div>;
}
</ui:copy>

The line-number extension mounts with readable text, before language or debugger capabilities. CodeMirror aligns numbers with logical lines through wrapping, scrolling and edits, including an empty final line. It shares the cached editor so attaching capabilities cannot reset numbering or undo.

## Paint saved evidence without changing the source

Read the authored coordinates from the same state that owns the source, then
convert them to editor coordinates. Source edits clear decorations inside the
editor transaction. A later reading can supply marks for the new saved file.
Visible rows get a background only, preserving syntax colors and independent
character-level authorship. The first line of a passage carries the number
marker and the existing right gutter supplies an accessible inspection action.

## Navigate without editing

Draw at most one density mark per two screen pixels and repaint on resize, text changes and scroll. The viewport rectangle comes from the existing editor layout. Pointer navigation and Home/End only dispatch a scroll effect, leaving selection and undo untouched.

The CodeMirror view and the Rust line index supply the same overview.
Exact-revision document symbols add landmarks independently of the density
and viewport readings. Marks from other files or invalid source positions
cannot move the viewport or appear on the minimap.

Qt and WinForms reserve the same strip as soon as the source pane opens.
The native buffer supplies bounded row samples and its visible interval.
The canvas can repaint on scroll without requesting new samples. A scroll
command carries the source revision and leaves native selection and history
with the source pane.

<ui:copy id="simple-document-minimap">
function Minimap({ buffer, specificationMarks = noSpecificationMarks, rust, desktop }: {
  buffer: Buffer; specificationMarks?: readonly SpecificationMark[]; rust?: RustPane; desktop?: DesktopOverview;
}) {
  const canvas = useRef<HTMLCanvasElement>(null);
  useSyncExternalStore(buffer.subscribe, buffer.snapshot);
  const { client, ready, uri } = useSimpleLanguage(buffer);
  const [symbols, setSymbols] = useState<{ sourceRevision: number; uri: string; namespace: string; client: typeof client; rows: number[] }>();
  const { text, sourceRevision, namespace, resourceDeleted } = buffer;
  const path = buffer.file.path;
  const marks = symbols?.sourceRevision === sourceRevision && symbols.uri === uri && symbols.namespace === namespace && symbols.client === client ? symbols.rows : undefined;
  useEffect(() => {
    if (!client || !ready || resourceDeleted || !sameDocumentUri(uri, documentUri(path))) return;
    let retired = false;
    let timer: ReturnType<typeof setTimeout> | undefined;
    let ticket = 0;
    const current = () => !retired && buffer.sourceRevision === sourceRevision && buffer.namespace === namespace &&
      buffer.file.path === path && !buffer.resourceDeleted;
    const refresh = () => {
      clearTimeout(timer);
      const attempt = ++ticket;
      if (!client.serverCapabilities?.documentSymbolProvider) return;
      timer = setTimeout(async () => {
        if (!current()) return;
        try {
          const result = await client.documentSymbols(uri);
          if (!current() || attempt !== ticket) return;
          const doc = rust || desktop ? undefined : editors.get(buffer)?.view.state.doc;
          const desktopOffset = desktop ? sourcePositionReader(text) : undefined;
          const rows = new Set<number>();
          for (const location of semanticLocations(result, uri)) {
            if (!sameDocumentUri(location.uri, uri) || !location.name || !location.kind ||
              ![2, 3, 4, 5, 6, 9, 10, 11, 12, 23].includes(location.kind)) continue;
            const position = location.range.start;
            if (desktopOffset) {
              if (desktopOffset(position) === undefined) continue;
            } else if (rust) {
              const at = rust.surface.offsetAt(position);
              if (at === undefined || beforeSplitScalar(text, at) !== at) continue;
            } else {
              if (!doc || position.line >= doc.lines) continue;
              const line = doc.line(position.line + 1);
              if (position.character > line.length || beforeSplitScalar(line.text, position.character) !== position.character) continue;
            }
            rows.add(position.line);
          }
          setSymbols({ sourceRevision, uri, namespace, client, rows: [...rows].sort((a, b) => a - b) });
        } catch { /* The source overview stays available. */ }
      }, 160);
    };
    const unsubscribe = client.onServerCapabilities(refresh);
    refresh();
    return () => { retired = true; clearTimeout(timer); unsubscribe(); };
  }, [buffer, client, ready, uri, path, text, sourceRevision, namespace, resourceDeleted, rust, desktop]);

  useEffect(() => {
    const rustSurface = rust?.surface, view = rust || desktop ? undefined : editors.get(buffer)?.view;
    const viewport = rustSurface?.viewport ?? view?.scrollDOM;
    const element = canvas.current;
    if (!element || !viewport && !desktop) return;
    let density: DesktopDensity | undefined, requested = 0, retired = false;
    const draw = () => {
      const height = element.clientHeight, width = 40;
      // Native paint supplies viewport data on every scroll. Refresh density
      // only for a different requested sample count or a new source effect.
      const samples = Math.max(1, Math.min(512, Math.ceil(height / 2)));
      if (desktop && height && requested !== samples) {
        requested = samples;
        if (!desktop.sample(text, samples, reading => {
          if (retired || requested !== samples) return;
          density = reading;
          if (reading) draw();
          else requested = 0;
        })) requested = 0;
      }
      element.width = width * devicePixelRatio; element.height = height * devicePixelRatio;
      const context = element.getContext("2d");
      if (!context || !height) return;
      const doc = view?.state.doc;
      const lines = density?.lines ?? rustSurface?.lineCount() ?? doc?.lines;
      if (!lines) return;
      const palette = getComputedStyle(element);
      context.scale(devicePixelRatio, devicePixelRatio);
      const rows = density?.lengths.length ?? Math.min(lines, Math.ceil(height / 2));
      context.fillStyle = palette.color;
      context.globalAlpha = .5;
      for (let row = 0; row < rows; row++) {
        const index = Math.floor(row * lines / rows);
        const length = density?.lengths[row] ?? rustSurface?.lineLength(index) ?? doc?.line(index + 1).length ?? 0;
        context.fillRect(2, row * height / rows, Math.min(36, length * .65), 1);
      }
      context.globalAlpha = .9;
      context.fillStyle = palette.color;
      for (const row of marks ?? []) {
        if (row < lines) context.fillRect(0, row / lines * height, 7, 2);
      }
      context.globalAlpha = .85;
      context.fillStyle = palette.getPropertyValue("--spec-mark").trim() || "#976013";
      for (const { first, last, status } of specificationMarks) {
        const markWidth = status === "uncovered" ? 6 : status === "unknown" ? 4 : 2;
        context.fillRect(width - markWidth, (first - 1) / lines * height,
          markWidth, Math.max(2, (last - first + 1) / lines * height));
      }
      let first = 0, last = 0;
      const native = desktop?.visible();
      if (native) {
        first = native.first;
        last = native.last;
      } else if (desktop) return;
      else if (rustSurface) {
        const visible = rustSurface.visibleRows();
        first = visible[0]?.line ?? 0;
        last = visible.at(-1)?.line ?? first;
      } else if (view && doc && viewport) {
        first = doc.lineAt(view.lineBlockAtHeight(viewport.scrollTop).from).number - 1;
        last = doc.lineAt(view.lineBlockAtHeight(Math.min(view.contentHeight, viewport.scrollTop + viewport.clientHeight)).to).number - 1;
      }
      context.fillStyle = palette.color;
      context.globalAlpha = .18;
      context.fillRect(0, first / lines * height, width, Math.max(4, (last - first + 1) / lines * height));
    };
    const observer = new ResizeObserver(draw);
    observer.observe(element);
    viewport?.addEventListener("scroll", draw, { passive: true });
    const stop = desktop?.observe(draw);
    draw();
    return () => {
      retired = true;
      observer.disconnect();
      viewport?.removeEventListener("scroll", draw);
      stop?.();
    };
  }, [buffer, text, specificationMarks, rust, marks, desktop]);

  const jump = (fraction: number) => {
    if (desktop) { desktop.jump(fraction); return; }
    if (rust) {
      if (currentRustSource(buffer) !== rust) return;
      const lines = rust.surface.lineCount();
      rust.surface.scrollToLine(Math.max(0, Math.min(lines - 1, Math.floor(fraction * lines))));
      return;
    }
    const view = editors.get(buffer)?.view;
    if (!view) return;
    const line = view.state.doc.line(Math.max(1, Math.min(view.state.doc.lines, 1 + Math.floor(fraction * view.state.doc.lines))));
    view.dispatch({ effects: EditorView.scrollIntoView(line.from, { y: "center" }) });
  };
  return <canvas ref={canvas} className="minimap" role="navigation" aria-label="Document minimap" tabIndex={0}
    data-landmarks={marks?.join(",") ?? ""}
    onPointerDown={event => { event.currentTarget.setPointerCapture(event.pointerId); jump((event.clientY - event.currentTarget.getBoundingClientRect().top) / event.currentTarget.clientHeight); }}
    onPointerMove={event => { if (event.buttons) jump((event.clientY - event.currentTarget.getBoundingClientRect().top) / event.currentTarget.clientHeight); }}
    onKeyDown={event => { if (event.key === "Home" || event.key === "End") { event.preventDefault(); jump(event.key === "Home" ? 0 : 1); } }} />;
}
</ui:copy>

The same server session publishes diagnostics independently of semantic tokens. Map them into the existing editor after its language compartment attaches, so errors become hoverable marks without replacing the buffer. Bind Ctrl-Space explicitly because the completion navigation keymap only handles an already open menu.

## Attach the existing DAP session without replacing text

The browser simple editor now borrows the workspace debugger for supported plain-file languages and Hickory file blocks. Its host lives above the tab, while a compartment attaches breakpoints, paused lines, values and expression evaluation after the readable editor mounts. Callbacks dereference the latest session; moving the DOM preserves undo and selection. Dirty text suppresses positional observations and refuses launch until saved, because the workspace adapter executes saved files. The right rail is a fixed column and its menus float over content. Hickory blocks use the existing source-line mapping and choose their generated path as the launch target. The native frontends use the same engine debug protocol through workspace-owned controllers and fixed native rails.

## Admit an experimental Rust surface when a plain source pane opens

An explicit `source-editor=rust` query can preload the optional WebAssembly
asset beside `simple.html`. Choose the surface when the workspace buffer first
mounts. The same buffer keeps that choice across tab switches. A late or
failed load leaves the pane that already owns the selection and undo log in
place. Markdown, registered literate sources and CSV keep their specialized
workspace editors.

For an explicitly live tab, build with `HICKORY_SIMPLE_RUST_ROOM=1` and open
`simple.html?source-editor=rust-room`. A clean, registered document can use
the Rust room surface if the module is ready when its tab opens. Once the
first sync arrives, a fresh document read must match the preview bytes and
save guard before the surface enables edits.

The local room contract limits persisted live documents to 4 MiB. Check the
saved UTF-8 size before making a room connection. Open larger registered
sources with the bounded Rust editor and the ordinary guarded Save action.
The optional WebAssembly instance also provides the standalone buffer.

The live engine persists room edits. Keep the tab dirty until a guarded read
confirms the current exact text on disk. Save in live mode repeats that read.
Keep the session and detach its input when another tab takes focus. Remote
edits translate the inactive tab's selection and top visible source line.
Restore that view when the reader returns. Closing a clean tab releases the
input and the room.
Apply room replacements to the workspace's source mirror in the order Rust
committed them. Transferring inserted text and offsets keeps a small remote
edit from decoding the entire source in JavaScript.

The equation rail reads the same immutable source as the textarea. After the
parser loads, collect prose equations and explicit math blocks, skipping
literal code. Attach the reading only to the revision that produced it.
Use the existing browser rich-rendering size budget, and mount controls only
for visible rows. Multiple equations on one line share a single overflow
button. Its preview floats over the editor and can select the exact source.
For inline equations, measure the native source span on its row. Typeset
within that rectangle and leave the rest of the row at its existing
coordinates. Selecting the span, composing text, or receiving a peer
caret there reveals the native text. The gutter provides a full preview
for equations that need more space.
Tables share the rail and use the existing grid. Bind every grid write to
the source revision and the exact captured table range. A successful grid
edit advances its own capture, so the grid can stay open for another edit.
A peer edit invalidates the capture while leaving the grid available to read.

The workspace buffer owns saved identity and drafts. Forward each accepted Rust
transaction as one UTF-16 replacement of the current buffer. Use the same Save
route as other source panes. When an external workspace action changes the
buffer, refresh the Rust snapshot and translate the selection. During IME
composition defer that refresh, while rejecting any commit against the old
source.

When switching tabs, keep the native input window, undo stack and Rust
buffer together. Suspend the DOM updates and leave its last selection and
scroll position attached to the suspended editor. A different source
revision or a closed saved tab retires the editor. Bound the inactive
cache and release native allocations on eviction. Keep the selection, scroll
coordinates and undo transactions for an evicted tab, bound to the exact
workspace buffer and source text. A retained saved tab close or an
authoritative edit invalidates both kinds of saved state.

The Edit menu uses the same undo transactions as keyboard input. Update its
availability when history or edit permission changes. Source navigation
claims the workspace's guarded reveal once, then checks the line and UTF-16
column against the exact Rust snapshot. A reveal never has to read preceding
lines or split a Unicode scalar.

For display math, reserve the existing authored rows only when the whole
block is visible and occupies those rows by itself. The centered preview
renders over the native field after typesetting. A local selection, a remote
caret, or an active composition reveals the source. The gutter retains a
preview for clipped blocks or blocks that share a row with prose.

The standalone surface uses the same revision-scoped rich rail as the live
room. An oversized document keeps its bounded local input and normal guarded
Save while a worker locates previews. A grid edit goes through the mounted
surface and participates in source undo.

On a fresh large-file open, show a bounded source preview while a worker
validates and encodes the draft. Build the Rust rope in short main-thread
slices so the browser can keep displaying the draft and handling input.
If the source changes during either stage, discard the old result and
prepare the current draft. A retained editor can reattach immediately.

With the Rust browser editor selected, `source-wrap=prose` or
`source-wrap=code` opts the mounted editor into balanced wrapping. The
wrapped textarea still uses the same source guards and undo history.

The desktop workspace mirrors Qt's Replace All as one source revision.
Check every range against the original draft before changing the buffer,
then compose the new draft once from the ranges and untouched segments.

## Accept native selection only for the current source

The native desktop pane must update the workspace caret even when no text was
typed. A source revision is part of this observation: equal bytes alone do not
make an old event current. Validate both source UTF-16 endpoints, refusing split
surrogates and CRLF boundaries. Publish only a changed caret, leaving text,
dirty state and readonly permissions untouched. Closed-pane/namespace leases
remain checked by the receiver before calling this shared guard.

<ui:copy id="simple-desktop-source-selection">
export function applyDesktopSelection(
  target: { text: string; caretOffset: number; publish(): void },
  current: { source: string; revision: number },
  observed: { revision: number; anchor: number; caret: number },
): boolean {
  if (!Number.isSafeInteger(current.revision) || current.revision < 0 || observed.revision !== current.revision
    || target.text !== current.source) return false;
  const boundary = (offset: number) => {
    if (!Number.isSafeInteger(offset) || offset < 0 || offset > current.source.length) return false;
    const left = current.source.charCodeAt(offset - 1), right = current.source.charCodeAt(offset);
    return !(left === 13 && right === 10)
      && !(left >= 0xd800 && left <= 0xdbff && right >= 0xdc00 && right <= 0xdfff);
  };
  if (!boundary(observed.anchor) || !boundary(observed.caret)) return false;
  if (target.caretOffset !== observed.caret) {
    target.caretOffset = observed.caret;
    target.publish();
  }
  return true;
}

</ui:copy>

A readonly buffer still permits caret observation. Check that publication cannot
change its permissions or text, and reject a stale revision despite identical
source, a changed source and each invalid endpoint independently.

<ui:copy id="simple-desktop-source-selection-test">
import { expect, it } from "vitest";
import { applyDesktopSelection } from "./DesktopSourceSelection";

function setup() {
  let publications = 0;
  const target = { text: "a🐝\r\nb", caretOffset: 0, readonly: true, dirty: false,
    publish() { publications++; } };
  return { target, current: { source: target.text, revision: 7 }, publications: () => publications };
}

it("publishes a native caret without editing source, dirty state or readonly permission", () => {
  const { target, current, publications } = setup();
  expect(applyDesktopSelection(target, current, { revision: 7, anchor: 1, caret: 5 })).toBe(true);
  expect(target).toMatchObject({ text: "a🐝\r\nb", caretOffset: 5, readonly: true, dirty: false });
  expect(publications()).toBe(1);
  expect(applyDesktopSelection(target, current, { revision: 7, anchor: 3, caret: 5 })).toBe(true);
  expect(publications()).toBe(1);
});

it("rejects an old revision even when source bytes agree, and a changed current source", () => {
  const { target, current, publications } = setup();
  expect(applyDesktopSelection(target, current, { revision: 6, anchor: 0, caret: 5 })).toBe(false);
  target.text += "!";
  expect(applyDesktopSelection(target, current, { revision: 7, anchor: 0, caret: 5 })).toBe(false);
  expect(target.caretOffset).toBe(0);
  expect(publications()).toBe(0);
});

it.each([-1, 2, 4, 7, 1.5, NaN, Infinity])("rejects invalid or split UTF-16/CRLF endpoint %s", offset => {
  const { target, current, publications } = setup();
  for (const [anchor, caret] of [[0, offset], [offset, 5]]) {
    expect(applyDesktopSelection(target, current, { revision: 7, anchor, caret })).toBe(false);
  }
  expect(target.caretOffset).toBe(0);
  expect(publications()).toBe(0);
});

</ui:copy>

The bounded browser surface keeps the worker index packed across edits. Read
its unchanged portions through shifted viewport offsets and measure against
the new input geometry. The worker's current result restores table editing
after confirming the current source range.

The workspace language session also serves the Rust textarea. For occurrence
highlights, wait for a settled caret and retain its pane and exact draft
revision while the provider replies. Reject responses for an older caret,
closed pane or edited source. Convert valid provider ranges through the Rust
line index and measure only visible ranges. The marks sit over the native
text without taking input, moving the caret, or changing scroll geometry.

Native desktop panes report selection and viewport together. Retain the
reported view only while its delivered draft is current. A navigation
destination is a reveal of that draft, and Back advances only after the
native pane acknowledges the restored view. The Edit menu also forwards
column selection and adjacent-caret commands to the retained native pane.
The pane builds the selection group directly from its current draft.

A patch with an explicit ID gets a gutter preview in the exact worker
index. Keep the opened preview mounted during the next index build so the
comparison retains focus and history after regeneration. The shared patch
editor can write back through the Rust source host only while the original
buffer revision, text, and write permission still match. The native batch
retains the outer selection and preserves the patch's authored line endings.

Previews attach to the native text host as a sibling. Opening a clip keeps the
authored editor, its selection and its undo history mounted.

<ui:copy id="simple-browser-rust-source">
import type { EditorBuffer, EditorDocument, EditorSnapshot, SourceReplacement, Span } from "../../examples/rust-editor/buffer";
import { sourceChangeOffset, type SourcePatch } from "./ChangePlan";

type RustSourceHost = typeof import("../../examples/rust-editor/Editor");
type OpenRustSource = Awaited<ReturnType<typeof import("../../examples/rust-editor/buffer").loadEditor>>;
type RustSourceModules = { host: RustSourceHost; open: OpenRustSource };
type ObserveSource = Parameters<NonNullable<EditorDocument["observeRemote"]>>[0];
type NativeRoomHost = typeof import("../../examples/rust-editor/buffer");
type RustRoomModules = { host: RustSourceHost; native: NativeRoomHost } & Awaited<ReturnType<NativeRoomHost["loadPackagedEditorRoom"]>>;

let readyRustRoom: RustRoomModules | undefined;
const rustRoomLoading = typeof window !== "undefined" && new URLSearchParams(window.location.search).get("source-editor") === "rust-room"
  ? Promise.all([import("../../examples/rust-editor/Editor"), import("../../examples/rust-editor/buffer")]).then(async ([host, native]) => {
    readyRustRoom = { host, native, ...await native.loadPackagedEditorRoom(window.location.href) };
  }).catch(() => { /* Keep the ordinary source editor if the optional room assets are unavailable. */ })
  : undefined;

let readyRustSource: RustSourceModules | undefined;
let rustSourceLoading: Promise<void> | undefined;

function preloadRustWorkspaceSource(): Promise<void> | undefined {
  if (typeof window === "undefined" || new URLSearchParams(window.location.search).get("source-editor") !== "rust") return;
  const asset = import.meta.env.VITE_HICKORY_RUST_EDITOR_ASSET as string | undefined;
  if (asset === "") return;
  return rustSourceLoading ??= Promise.all([
    import("../../examples/rust-editor/Editor"),
    import("../../examples/rust-editor/buffer"),
    fetch(new URL(asset ?? "hick_editor.wasm", window.location.href)),
  ]).then(async ([host, native, response]) => {
    if (!response.ok) return;
    readyRustSource = { host, open: await native.loadEditor(await response.arrayBuffer()) };
  }).catch(() => { /* The standard source surface remains available. */ });
}

void preloadRustWorkspaceSource();

function connectRustWorkspaceSource(modules: RustSourceModules, buffer: Buffer, current: () => boolean, prepared?: EditorBuffer) {
  let source = buffer.text;
  if (!prepared && /[\uD800-\uDFFF]/u.test(source)) throw new Error("The Rust editor requires valid Unicode source.");
  const native = prepared ?? modules.open(new TextEncoder().encode(source));
  let subscriber: ObserveSource | undefined;
  let composing = false, closed = false;
  let queued = false;

  function synchronizeSource() {
    queued = false;
    const next = buffer.text;
    if (closed || composing || next === source) return;
    const { old, text } = modules.host.changedSpan(source, next);
    const delta = text.length - (old.end - old.start);
    const finish = subscriber?.((offset, right = true) => () => {
      if (offset < old.start || offset === old.start && !right) return offset;
      if (offset >= old.end) return offset + delta;
      return old.start + (right ? text.length : 0);
    });
    const base = native.snapshot();
    try {
      if (!native.replace(base, old, text)) return;
      source = next;
      finish?.();
    } finally { base.close(); }
  }

  function writable() {
    // Saving captures a separate publication snapshot. The editor keeps
    // accepting draft changes while the server confirms that snapshot.
    return !closed && current() && !buffer.readonly && !buffer.resourceDeleted && buffer.text === source;
  }

  const unsubscribe = buffer.subscribe(() => {
    if (source === buffer.text || queued || composing) return;
    queued = true;
    queueMicrotask(synchronizeSource);
  });
  return {
    document: {
      snapshot: () => native.snapshot(),
      initialCaret: () => buffer.caretOffset,
      replace(base: EditorSnapshot, range: Span, text: string) {
        if (!writable()) return false;
        if (!native.replace(base, range, text)) return false;
        source = source.slice(0, range.start) + text + source.slice(range.end);
        buffer.caretOffset = range.start + text.length;
        buffer.edit(source);
        return true;
      },
      replaceMany(base: EditorSnapshot, edits: readonly SourceReplacement[]) {
        if (!writable()) return false;
        const next = sourceAfterBatch(source, edits);
        if (next === undefined || !native.replaceMany(base, edits)) return false;
        source = next;
        buffer.edit(next);
        return true;
      },
      observeRemote(listener: ObserveSource) {
        subscriber = listener;
        return () => { if (subscriber === listener) subscriber = undefined; };
      },
      deferRemote(deferred: boolean) {
        composing = deferred;
        if (!composing) synchronizeSource();
      },
      publishCaret(_snapshot: EditorSnapshot, offset: number | undefined) {
        if (closed || offset === undefined || buffer.text !== source || buffer.caretOffset === offset) return;
        buffer.caretOffset = offset;
        buffer.publish();
      },
    } satisfies EditorDocument,
    currentText: () => source,
    close() { closed = true; unsubscribe(); native.close(); },
  };
}

type WorkspaceDocumentProps = Parameters<typeof WorkspaceDocument>[0];

type DesktopSignal<A extends unknown[]> = {
  connect(listener: (...args: A) => void): void;
  disconnect(listener: (...args: A) => void): void;
};
type DesktopLanguageBridge = {
  caretLanguageChanged: DesktopSignal<[string, number, number, number, string, string]>;
  caretCompletionSelected: DesktopSignal<[string, number, number, number]>;
  caretCompletionChosen: DesktopSignal<[string, number, number, number, boolean]>;
  sourceHoverChanged: DesktopSignal<[string, number, number, number]>;
  presentSourceHover(id: string, revision: number, sequence: number, text: string): void;
  presentCaretLanguage(id: string, revision: number, sequence: number, content: string): void;
  applyCaretCompletion(id: string, revision: number, sequence: number, edits: string, selection: number,
    done: (accepted: boolean) => void): void;
  requestCaretNavigation(id: string, query: SemanticQuery, text: string): void;
};
type DesktopSourceBridge = {
  openPane(id: string, source: string, caret: number, readOnly: boolean, markdown: boolean, done: (accepted: boolean) => void): void;
  replacePane(id: string, revision: number, source: string, caret: number, done: (accepted: boolean) => void): void;
  placePane(id: string, x: number, y: number, width: number, height: number): void;
  occludePane?(id: string, x: number, y: number, width: number, height: number): void;
  readMinimapDensity?(id: string, revision: number, samples: number, done: (reading: DesktopDensity | null) => void): void;
  scrollMinimap?(id: string, revision: number, line: number, end: boolean): void;
  revealPane?(id: string, revision: number, anchor: number, caret: number, viewport: string,
    done: (accepted: boolean) => void): void;
  applyReviewedDraft?(id: string, revision: number, anchor: number, caret: number, edits: string,
    done: (accepted: boolean) => void): void;
  applyReviewedDraftGroup?(drafts: string, done: (accepted: boolean) => void): void;
  setReadOnly(id: string, value: boolean): void;
  setSourcePairPath?(id: string, path: string): void;
  presentAuthorship?(id: string, revision: number, ranges: readonly [number, number][]): void;
  presentSemanticColors?(id: string, revision: number, ranges: [number, number, number][]): void;
  presentInlayHints?(id: string, revision: number, rows: {end: number; label: string}[]): void;
  presentFileReferences?(id: string, revision: number, ranges: readonly [number, number][]): void;
  fileReferenceRequested?: DesktopSignal<[string, number, number]>;
  presentDiagnostics?(id: string, revision: number, marks: SourceDiagnosticMark[]): void;
  openFind?(id: string): void;
  requestCaretCompletion?(id: string): void;
  requestSourceCommand?(id: string, command: DesktopSourceCommand): void;
  applySelectionCommand?(id: string, revision: number, ticket: number, anchor: number, caret: number,
    done: (epoch: number | false) => void): void;
  closePane(id: string): void;
  sourceEdited: DesktopSignal<[string, number, number, number, string]>;
  sourceBatchEdited?: DesktopSignal<[string, number, SourceReplacement[], number]>;
  sourceSelectionChanged?: DesktopSignal<[string, number, number, number]>;
  sourceViewChanged?: DesktopSignal<[string, number, DesktopViewport]>;
  historyRequested?: DesktopSignal<[string, number]>;
  sourceFocused?: DesktopSignal<[string]>;
  sourceCommandRequested?: DesktopSignal<[string, number, number, number, string, number, number]>;
  saveRequested: DesktopSignal<[string]>;
} & Partial<DesktopLanguageBridge>;
type DesktopRoomBridge = DesktopSourceBridge & {
  collaboration: true;
  openRoomPane(id: string, document: string, source: string, caret: number, done: (accepted: boolean) => void): void;
  decideRoomAdmission(id: string, ticket: number, allow: boolean): void;
  roomAdmission: DesktopSignal<[string, number]>;
  roomEdited: DesktopSignal<[string, number, SourceReplacement[]]>;
  roomState: DesktopSignal<[string, string]>;
};
type DesktopViewport = {anchor: number; caret: number; top: number; origin: number; horizontal: number; column: number; beforeWrap: boolean;
  firstVisible?: number; lastVisible?: number};
type DesktopDraftRequest = { id: string; revision: number; anchor: number; caret: number;
  afterAnchor: number; afterCaret: number; edits: SourcePatch["edits"] };
type DesktopDraft = {
  bridge: DesktopSourceBridge;
  request: DesktopDraftRequest;
  adopt(): void;
};
type DesktopSource = {
  readonly view: DesktopViewport | undefined;
  readonly interaction: number;
  sourceCommand(command: DesktopSourceCommand): boolean;
  reveal(anchor: number, caret: number, viewport?: DesktopViewport): Promise<boolean>;
  apply(patch: SourcePatch): Promise<boolean>;
  prepareDraft(patch: SourcePatch): DesktopDraft | undefined;
};
const desktopSources = new WeakMap<Buffer, DesktopSource>();
const desktopRooms = new WeakMap<Buffer, ReturnType<typeof openDesktopRoom>>();
const openDesktopFind = new WeakMap<Buffer, () => boolean>();
const openDesktopCompletion = new WeakMap<Buffer, () => boolean>();

type DesktopDensity = { lines: number; lengths: number[] };
// The native view owns visible rows and scroll. Keep the density and viewport
// bound to that source revision before allowing the web minimap to use them.
function desktopOverview(bridge: DesktopSourceBridge, id: string,
  read: () => { revision: number; text: string } | undefined) {
  const listeners = new Set<() => void>();
  let viewport: { revision: number; first: number; last: number } | undefined;
  let density: { revision: number; lines: number } | undefined;
  return {
    observe(listener: () => void) { listeners.add(listener); return () => { listeners.delete(listener); }; },
    visible() { return viewport?.revision === read()?.revision ? viewport : undefined; },
    update(pane: string, revision: number, view: DesktopViewport) {
      if (pane !== id || revision !== read()?.revision) return;
      const first = view?.firstVisible, last = view?.lastVisible;
      if (typeof first !== "number" || typeof last !== "number" || !Number.isSafeInteger(first) ||
          !Number.isSafeInteger(last) || first < 0 || last < first) return;
      if (viewport?.revision === revision && viewport.first === first && viewport.last === last) return;
      viewport = { revision, first, last };
      for (const listener of listeners) listener();
    },
    sample(text: string, samples: number, done: (reading: DesktopDensity | undefined) => void) {
      const source = read();
      if (!source || source.text !== text || !bridge.readMinimapDensity) return false;
      bridge.readMinimapDensity(id, source.revision, samples, answer => {
        const current = read();
        if (current?.revision !== source.revision || current.text !== source.text || !answer ||
            !Number.isSafeInteger(answer.lines) || answer.lines < 1 || !Array.isArray(answer.lengths) ||
            answer.lengths.length !== Math.min(answer.lines, samples) ||
            !answer.lengths.every(length => Number.isSafeInteger(length) && length >= 0 && length <= 64)) {
          done(undefined);
          return;
        }
        density = { revision: source.revision, lines: answer.lines };
        done(answer);
      });
      return true;
    },
    jump(fraction: number) {
      const current = read();
      if (!density || current?.revision !== density.revision || !Number.isFinite(fraction)) return;
      const line = Math.max(0, Math.min(density.lines - 1, Math.floor(fraction * density.lines)));
      bridge.scrollMinimap?.(id, current.revision, line, fraction >= 1);
    },
  };
}
type DesktopOverview = ReturnType<typeof desktopOverview>;

function openDesktopRoom(bridge: DesktopRoomBridge, buffer: Buffer, current: () => boolean, caret: number) {
  const { file, namespace, saveGuard, base } = buffer;
  const document = file.doc_id!;
  const id = crypto.randomUUID();
  let source = base, revision = 0, closed = false, synced = false;
  let ticket = 0, retries = 0;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let detach = () => {};
  let detachedFallback = () => {};
  const owns = () => !closed && current() && buffer.liveRoom === room && buffer.file === file &&
    buffer.namespace === namespace && !buffer.resourceDeleted && !buffer.readonly && buffer.text === source;
  const status = (value: string) => {
    if (room.status !== value) { room.status = value; buffer.publish(); }
  };
  const queueConfirmation = () => {
    ticket++;
    clearTimeout(timer);
    retries = 0;
    if (synced && buffer.dirty) timer = setTimeout(() => void confirmDisk(), 500);
  };
  async function confirmDisk() {
    clearTimeout(timer);
    if (!owns() || !synced || !buffer.dirty) return;
    const generation = ++ticket;
    const snapshot = source;
    const observed = await api.doc(document).catch(() => undefined);
    if (!owns() || ticket !== generation || source !== snapshot || !synced) return;
    if (observed?.id === document && observed.path === file.path && observed.source === snapshot && observed.save_guard) {
      buffer.base = snapshot;
      buffer.saveGuard = observed.save_guard;
      room.pending = false;
      status("Live room · saved");
      buffer.publish();
      buffer.editorHistoryChanged();
    } else if (++retries < 8) timer = setTimeout(() => void confirmDisk(), 400);
    else status("Live room · save unconfirmed");
  }
  const admit = (pane: string, attempt: number) => {
    if (pane !== id) return;
    void api.doc(document).then(value => bridge.decideRoomAdmission(id, attempt, owns() &&
      value.id === document && value.path === file.path && value.source === base &&
      value.save_guard === saveGuard && buffer.saveGuard === saveGuard),
    () => bridge.decideRoomAdmission(id, attempt, false));
  };
  const edited = (pane: string, from: number, edits: SourceReplacement[]) => {
    if (pane !== id || closed) return;
    if (!owns() || from !== revision || !Array.isArray(edits)) { room.close(); return; }
    let next = source;
    for (const edit of edits) {
      if (!Number.isSafeInteger(edit.start) || !Number.isSafeInteger(edit.end) || typeof edit.text !== "string" ||
          edit.start < 0 || edit.end < edit.start || edit.end > next.length) { room.close(); return; }
      next = next.slice(0, edit.start) + edit.text + next.slice(edit.end);
    }
    revision++;
    if (next === source) { references?.refresh(); return; }
    buffer.text = source = next;
    buffer.sourceRevision++;
    room.pending = true;
    status(synced ? "Live room · writing" : "Live room · offline draft");
    buffer.publish();
    buffer.editorHistoryChanged();
    queueConfirmation();
  };
  const state = (pane: string, value: string) => {
    if (pane !== id || closed) return;
    if (value === "failed" && !buffer.dirty) { room.close(); return; }
    synced = value === "synced";
    ticket++;
    status(synced ? buffer.dirty ? "Live room · writing" : "Live room · saved"
      : value === "failed" ? "Live room · unavailable" : value === "connecting" ? "Live room · connecting"
      : buffer.dirty ? "Live room · offline draft" : "Live room · offline");
    queueConfirmation();
    references?.refresh();
  };
  const selected = (pane: string, base: number, anchor: number, caret: number) => {
    if (pane === id && owns()) applyDesktopSelection(buffer, { source, revision }, { revision: base, anchor, caret });
  };
  const overview = desktopOverview(bridge, id, () => owns() ? { revision, text: source } : undefined);
  const visible = (pane: string, base: number, view: DesktopViewport) => {
    overview.update(pane, base, view);
    selected(pane, base, view.anchor, view.caret);
  };
  const save = (pane: string) => { if (pane === id) void room.confirm(); };
  const room = {
    status: "Live room · connecting", pending: false,
    async confirm() { retries = 0; await confirmDisk(); },
    close() {
      if (closed) return;
      closed = true;
      clearTimeout(timer);
      const showRetainedDraft = detachedFallback;
      detach();
      unsubscribe();
      references?.dispose();
      bridge.roomAdmission.disconnect(admit);
      bridge.roomEdited.disconnect(edited);
      bridge.roomState.disconnect(state);
      bridge.saveRequested.disconnect(save);
      if (bridge.sourceViewChanged) bridge.sourceViewChanged.disconnect(visible);
      else bridge.sourceSelectionChanged?.disconnect(selected);
      bridge.closePane(id);
      desktopRooms.delete(buffer);
      if (!buffer.dirty && buffer.liveRoom === room) { buffer.liveRoom = undefined; buffer.publish(); }
      else status("Live room · draft retained");
      showRetainedDraft();
    },
  };
  buffer.liveRoom = room;
  const references = attachDesktopFileReferences(bridge, id, buffer, () => synced && owns() ? { revision, text: source } : undefined);
  const unsubscribe = buffer.subscribe(() => { if (!owns()) room.close(); else references?.refresh(); });
  bridge.roomAdmission.connect(admit);
  bridge.roomEdited.connect(edited);
  bridge.roomState.connect(state);
  bridge.saveRequested.connect(save);
  if (bridge.sourceViewChanged) bridge.sourceViewChanged.connect(visible);
  else bridge.sourceSelectionChanged?.connect(selected);
  const ready = new Promise<boolean>(resolve => bridge.openRoomPane(id, document, base, caret, accepted => {
    if (!accepted) room.close();
    if (closed && accepted) bridge.closePane(id);
    resolve(accepted && !closed);
  }));
  let painted: RecordedAuthorship | undefined;
  let paintedRevision = -1;
  return { ready, overview, presentAuthorship: (reading: RecordedAuthorship | undefined) => {
    if (!synced || !owns() || (painted === reading && paintedRevision === revision)) return;
    bridge.presentAuthorship?.(id, revision, reading?.agent_ranges ?? []);
    painted = reading;
    paintedRevision = revision;
  }, openFind: () => {
    if (closed || !bridge.openFind) return false;
    bridge.openFind(id);
    return true;
  }, attach(element: HTMLElement, fallback: () => void) {
    detach();
    detachedFallback = fallback;
    const place = () => {
      const rect = element.getBoundingClientRect();
      bridge.placePane(id, Math.round(rect.left), Math.round(rect.top), Math.round(rect.width), Math.round(rect.height));
    };
    const observer = new ResizeObserver(place);
    observer.observe(element);
    window.addEventListener("scroll", place, true);
    place();
    const cleanup = () => {
      observer.disconnect();
      window.removeEventListener("scroll", place, true);
      if (detach === cleanup) {
        bridge.placePane(id, 0, 0, 0, 0);
        detach = () => {};
        detachedFallback = () => {};
      }
    };
    return detach = cleanup;
  } };
}
const desktopSource = typeof window === "undefined" ? undefined : (() => {
  const host = window as Window & {
    hickoryQtSource?: Promise<DesktopSourceBridge | null>;
    hickoryWinFormsSource?: Promise<DesktopSourceBridge | null>;
  };
  return host.hickoryQtSource ?? host.hickoryWinFormsSource;
})();

import { WorkspaceMediaEmbeds } from "../components/AgentMedia";

function DesktopSourcePane(props: WorkspaceDocumentProps) {
  const { buffer, current } = props;
  const language = useSimpleLanguage(buffer);
  const languageRef = useRef(language);
  languageRef.current = language;
  const authorship = useRef(props.authorship);
  authorship.current = props.authorship;
  const lease = useRef(current);
  lease.current = current;
  const sourceFocus = useRef(props.onNativeFocus);
  sourceFocus.current = props.onNativeFocus;
  const placeholder = useRef<HTMLDivElement>(null);
  const refresh = useRef<(() => void) | undefined>(undefined);
  const [overview, setOverview] = useState<DesktopOverview>();
  const [state, setState] = useState<"opening" | "ready" | "fallback" | "conflict">("opening");
  useLayoutEffect(() => {
    let disposed = false;
    let disconnect = () => {};
    const id = crypto.randomUUID();
    const timer = window.setTimeout(() => setState("fallback"), 3000);
    void desktopSource?.then(async bridge => {
      if (disposed) return;
      const roomBridge = bridge as Partial<DesktopRoomBridge> | null;
      if (roomBridge?.collaboration && buffer.startupWorkspace !== undefined) {
        // Startup can show file text before the engine confirms its document identity.
        await new Promise<void>(resolve => {
          const stop = buffer.subscribe(() => {
            if (buffer.startupWorkspace === undefined) { stop(); resolve(); }
          });
          disconnect = () => { stop(); resolve(); };
        });
        if (disposed) return;
      }
      if (!bridge || !placeholder.current) {
        window.clearTimeout(timer); setState("fallback"); return;
      }
      const element = placeholder.current;
      const attachFind = (show: () => boolean) => {
        const find = () => !disposed && element.isConnected && show();
        openDesktopFind.set(buffer, find);
        const cleanup = disconnect;
        disconnect = () => {
          if (openDesktopFind.get(buffer) === find) openDesktopFind.delete(buffer);
          cleanup();
        };
      };
      let text = buffer.text;
      let revision = 0;
      let pending = false;
      let conflict = false;
      let opened = false;
      type DesktopReview = { revision: number; after: string; accepted: boolean; observed: boolean; resolve: (accepted: boolean) => void };
      let review: DesktopReview | undefined;
      const finishReview = (accepted: boolean) => {
        const pendingReview = review;
        review = undefined;
        pendingReview?.resolve(accepted);
      };
      const allowed = () => buffer.nativeDraftWritable && !buffer.resourceDeleted && !buffer.liveRoom
        && lease.current?.() !== false;
      const stop = () => {
        finishReview(false);
        conflict = true;
        bridge.setReadOnly(id, true);
        setState("conflict");
      };
      const caret = (source: string) => {
        let value = Math.min(Math.max(buffer.caretOffset, 0), source.length);
        const left = source.charCodeAt(value - 1), right = source.charCodeAt(value);
        if ((left === 13 && right === 10) || (left >= 0xd800 && left <= 0xdbff && right >= 0xdc00 && right <= 0xdfff)) value--;
        return value;
      };
      const existing = desktopRooms.get(buffer);
      if (existing || (roomBridge?.collaboration && typeof roomBridge.openRoomPane === "function" && buffer.file.doc_id &&
          !buffer.liveRoom && !buffer.readonly && !buffer.resourceDeleted && !buffer.dirty && !buffer.saving &&
          buffer.saveGuard && lease.current?.() !== false && !exceedsRoomSize(buffer.base))) {
        const session = existing ?? openDesktopRoom(bridge as DesktopRoomBridge, buffer, () => lease.current?.() !== false, caret(text));
        desktopRooms.set(buffer, session);
        void session.ready.then(accepted => {
          if (disposed) return;
          window.clearTimeout(timer);
          if (!accepted || !element.isConnected) { setState("fallback"); return; }
          disconnect = session.attach(element, () => setState("fallback"));
          setOverview(session.overview);
          attachFind(session.openFind);
          refresh.current = () => session.presentAuthorship(authorship.current);
          const cleanup = disconnect;
          disconnect = () => { refresh.current = undefined; cleanup(); };
          refresh.current();
          setState("ready");
        });
        return;
      }
      let painted: RecordedAuthorship | undefined;
      let paintedRevision = -1, pairingPath: string | undefined;
      const synchronize = () => {
        if (!opened || disposed || conflict || pending) return;
        const next = buffer.text;
        if (next === text) {
          if (pairingPath !== buffer.file.path) {
            pairingPath = buffer.file.path;
            bridge.setSourcePairPath?.(id, pairingPath);
          }
          bridge.setReadOnly(id, !allowed());
          const reading = buffer.dirty ? undefined : authorship.current;
          if (painted !== reading || paintedRevision !== revision) {
            bridge.presentAuthorship?.(id, revision, reading?.agent_ranges ?? []);
            painted = reading;
            paintedRevision = revision;
          }
          references?.refresh();
          return;
        }
        pending = true;
        bridge.setReadOnly(id, true);
        bridge.replacePane(id, revision, next, caret(next), accepted => {
          if (disposed || conflict) return;
          pending = false;
          if (!accepted) { stop(); return; }
          revision++;
          text = next;
          synchronize();
          reveal(buffer.file.path);
        });
      };
      const edited = (pane: string, base: number, start: number, end: number, inserted: string) => {
        if (disposed || conflict || pane !== id) return;
        if (!allowed() || pending || base !== revision || buffer.text !== text
          || !Number.isSafeInteger(start) || !Number.isSafeInteger(end) || start < 0 || end < start || end > text.length) {
          stop(); return;
        }
        revision++;
        text = text.slice(0, start) + inserted + text.slice(end);
        buffer.caretOffset = start + inserted.length;
        buffer.editNativeDraft(text);
      };
      const batchEdited = (pane: string, base: number, edits: SourceReplacement[], selection: number) => {
        if (disposed || conflict || pane !== id) return;
        if (!allowed() || pending || base !== revision || buffer.text !== text || !Array.isArray(edits) || !edits.length) {
          stop(); return;
        }
        const parts: string[] = [];
        let through = 0;
        for (const edit of edits) {
          if (!edit || !Number.isSafeInteger(edit.start) || !Number.isSafeInteger(edit.end)
            || edit.start < through || edit.end < edit.start || edit.end > text.length || typeof edit.text !== "string") {
            stop(); return;
          }
          parts.push(text.slice(through, edit.start), edit.text);
          through = edit.end;
        }
        parts.push(text.slice(through));
        const next = parts.join("");
        if (!Number.isSafeInteger(selection) || selection < 0 || selection > next.length) { stop(); return; }
        revision++;
        text = next;
        buffer.caretOffset = selection;
        buffer.editNativeDraft(text);
        if (review?.revision === base) {
          if (review.after !== next) finishReview(false);
          else {
            review.observed = true;
            if (review.accepted) finishReview(true);
          }
        }
      };
      const selected = (pane: string, base: number, anchor: number, caret: number) => {
        if (disposed || conflict || pending || pane !== id || lease.current?.() === false) return;
        applyDesktopSelection(buffer, { source: text, revision }, { revision: base, anchor, caret });
      };
      const readable = () => opened && !disposed && !conflict && !pending && buffer.text === text && lease.current?.() !== false;
      const minimap = desktopOverview(bridge, id, () => readable() ? { revision, text } : undefined);
      let viewed: { revision: number; viewport: DesktopViewport } | undefined;
      let interaction = 0;
      const prepareDraft = (patch: SourcePatch) => {
        const view = desktop.view;
        if (!view || !allowed() || buffer.saving || review || patch.path !== buffer.file.path ||
            patch.before !== text || !patch.edits.length) return;
        const map = (at: number) => {
          let shift = 0;
          for (const edit of patch.edits) {
            if (at <= edit.from) break;
            if (at < edit.to) return edit.from + shift + edit.text.length;
            shift += edit.text.length - (edit.to - edit.from);
          }
          return at + shift;
        };
        return { id, revision, anchor: view.anchor, caret: view.caret,
          afterAnchor: map(view.anchor), afterCaret: map(view.caret), edits: patch.edits };
      };
      const desktop: DesktopSource = {
        get view() { return readable() && viewed?.revision === revision ? viewed.viewport : undefined; },
        get interaction() { return interaction; },
        sourceCommand(command) {
          if (!readable() || !bridge.requestSourceCommand ||
              ((isLineCommand(command) || isMultiSelectionCommand(command) || command === "toggleLineComment") &&
              (!allowed() || buffer.saving || review))) return false;
          bridge.requestSourceCommand(id, command);
          return true;
        },
        reveal(anchor, caret, viewport) {
          return new Promise(resolve => {
            if (!readable() || !bridge.revealPane) { resolve(false); return; }
            const expected = revision;
            bridge.revealPane(id, revision, anchor, caret, viewport ? JSON.stringify(viewport) : "",
              accepted => resolve(accepted && expected === revision && readable()));
          });
        },
        prepareDraft(patch) {
          const request = prepareDraft(patch), send = bridge.applyReviewedDraftGroup;
          if (!request || !send) return;
          return {
            bridge,
            request,
            adopt() {
              revision++;
              text = patch.after;
              const at = request.afterCaret;
              buffer.caretOffset = text[at - 1] === "\r" && text[at] === "\n" ? at + 1 : at;
            },
          };
        },
        apply(patch) {
          return new Promise(resolve => {
            const request = prepareDraft(patch);
            if (!request || !bridge.applyReviewedDraft) { resolve(false); return; }
            const transaction: DesktopReview = { revision, after: patch.after, accepted: false, observed: false, resolve };
            review = transaction;
            bridge.applyReviewedDraft(id, revision, request.anchor, request.caret,
              JSON.stringify({ edits: patch.edits, anchor: request.afterAnchor, caret: request.afterCaret }), accepted => {
                if (review !== transaction) return;
                if (!accepted) finishReview(false);
                else {
                  transaction.accepted = true;
                  if (transaction.observed) finishReview(true);
                }
              });
          });
        },
      };
      const observeView = (pane: string, base: number, viewport: DesktopViewport) => {
        if (pane !== id || !readable() || !viewport ||
            ![viewport.top, viewport.origin, viewport.horizontal, viewport.column].every(value => Number.isSafeInteger(value) && value >= 0) ||
            viewport.origin > text.length || typeof viewport.beforeWrap !== "boolean") return;
        if (!applyDesktopSelection(buffer, { source: text, revision }, { revision: base, anchor: viewport.anchor, caret: viewport.caret })) return;
        const before = viewed?.revision === revision ? viewed.viewport : undefined;
        viewed = { revision, viewport };
        minimap.update(pane, base, viewport);
        if (!before || before.anchor !== viewport.anchor || before.caret !== viewport.caret || before.top !== viewport.top ||
            before.origin !== viewport.origin || before.horizontal !== viewport.horizontal || before.column !== viewport.column ||
            before.beforeWrap !== viewport.beforeWrap) interaction++;
        inlays?.refresh();
      };
      const reveal = (path: string) => {
        if (path !== buffer.file.path || !readable() || !bridge.revealPane) return;
        const position = claimRevealPosition(path, text, element);
        if (!position) return;
        if (position.restoreView) {
          void Promise.resolve(position.restoreView()).then(restored => { if (restored) position.onRevealed?.(); });
          return;
        }
        try {
          const anchor = sourceChangeOffset(text, {line: position.line - 1, character: position.character ?? 0});
          const end = position.selectionEnd;
          const caret = end ? Math.max(anchor, sourceChangeOffset(text, {line: end.line - 1, character: end.character})) : anchor;
          void desktop.reveal(anchor, caret).then(accepted => {
            if (accepted) position.onRevealed?.();
            else if (readable()) buffer.setCompletionNotice("The native source moved. Query the location again.");
          });
        } catch {
          buffer.setCompletionNotice("The reported location no longer fits the source. Query again.");
        }
      };
      const save = (pane: string) => {
        if (pane === id && opened && !disposed && !conflict && !pending && allowed() && buffer.text === text) void buffer.save();
      };
      const history = (pane: string, direction: number) => {
        if (pane === id && readable() && (direction === -1 || direction === 1)) desktopHistoryCommands.get(buffer)?.(direction);
      };
      const focus = (pane: string) => {
        if (pane !== id || !element.isConnected || disposed || lease.current?.() === false) return;
        // The native widget has focus. Retire WebView's retained DOM focus
        // so reopening the Edit menu cannot restore an old Files button.
        const previous = element.ownerDocument.activeElement;
        if (previous instanceof HTMLElement) previous.blur();
        sourceFocus.current?.();
      };
      let selectionHistory: { revision: number; epoch: number; steps: ReadonlyArray<readonly [number, number]> } | undefined;
      let selectionRequest = 0;
      // The host's epoch detects a selection that went away and came back.
      // Only a successful native selection advances the shrink sequence.
      const select = (base: number, anchor: number, caret: number, command: SelectionCommand, epoch: number, ticket: number) => {
        const apply = bridge.applySelectionCommand;
        if (!apply || !Number.isSafeInteger(epoch) || !Number.isSafeInteger(ticket)) return;
        const request = ++selectionRequest;
        const source = text, path = buffer.file.path, file = buffer.file;
        const current = () => request === selectionRequest && readable() && revision === base && text === source && buffer.file === file;
        const steps = selectionHistory?.revision === base && selectionHistory.epoch === epoch ? selectionHistory.steps : [];
        const reveal = (target: readonly [number, number], remaining: typeof steps) => {
          if (!current()) return;
          apply.call(bridge, id, base, ticket, ...target, next => {
            if (next !== false && Number.isSafeInteger(next) && next >= 0 && current())
              selectionHistory = { revision: base, epoch: next, steps: remaining };
          });
        };
        if (command === "shrinkSelection") {
          const prior = steps.at(-1);
          if (prior) reveal(prior, steps.slice(0, -1));
          return;
        }
        const start = Math.min(anchor, caret), end = Math.max(anchor, caret);
        const expand = (range?: SyntaxSelection | null) => {
          if (!current()) return;
          const proposed = syntaxGrowth(source, start, end, range) ?? widerSourceRange(source, { start, end }, authoredLineMap(source));
          if (proposed) reveal(anchor > caret ? [proposed.end, proposed.start] : [proposed.start, proposed.end],
            [...steps, [anchor, caret]]);
        };
        void readSyntaxGrowth(path, source, [{ from: start, to: end }]).then(result => expand(result?.[0]));
      };
      // The native key or menu handler captures this selection before sending
      // it. Recheck that exact selection when the batch returns to the host.
      const sourceCommand = (pane: string, base: number, anchor: number, caret: number, command: string, epoch: number, ticket: number) => {
        if (pane !== id || !readable() || base !== revision || !validEditorOffset(text, anchor) || !validEditorOffset(text, caret)) return;
        if (isSelectionCommand(command)) { select(base, anchor, caret, command, epoch, ticket); return; }
        if (!allowed() || buffer.saving || review || !bridge.applyReviewedDraft) return;
        const lines = authoredLineMap(text);
        let edits: SourcePatch["edits"], afterAnchor: number, afterCaret: number;
        if (command === "toggleLineComment") {
          if (!Number.isSafeInteger(ticket) || ticket <= 0) return;
          const changes = lineCommentChanges(text, Math.min(anchor, caret), Math.max(anchor, caret), lines, buffer.file.path);
          if (!changes?.length) return;
          const mapping = ChangeSet.of(changes, text.length);
          edits = changes.map(({ from, to, insert }) => ({ from, to, text: insert }));
          afterAnchor = mapping.mapPos(anchor, -1);
          afterCaret = mapping.mapPos(caret, -1);
        } else {
          if (!isLineCommand(command)) return;
          const backward = anchor > caret;
          const plan = lineCommandEdit(text, { start: Math.min(anchor, caret), end: Math.max(anchor, caret),
            direction: backward ? "backward" : "forward" }, lines, command);
          if (!plan) return;
          const { change, target } = plan;
          edits = [{ from: change.at, to: change.at + change.removed.length, text: change.inserted }];
          afterAnchor = backward ? target.end : target.start;
          afterCaret = backward ? target.start : target.end;
        }
        bridge.applyReviewedDraft(id, base, anchor, caret, JSON.stringify({
          edits, anchor: afterAnchor, caret: afterCaret, ...(command === "toggleLineComment" ? { commandTicket: ticket } : {}),
        }), accepted => {
          if (!accepted && readable() && base === revision) buffer.setCompletionNotice("The native selection moved. Repeat the edit command.");
        });
      };
      const place = () => {
        const rect = element.getBoundingClientRect();
        bridge.placePane(id, Math.round(rect.left), Math.round(rect.top), Math.round(rect.width), Math.round(rect.height));
      };
      // The web preview floats above the native text control. Clip a hole
      // at its bounds and keep the native text layout at its existing size.
      const occlude = () => {
        const rect = element.ownerDocument.querySelector('[aria-label="Workspace change preview"]')?.getBoundingClientRect();
        if (!rect) { bridge.occludePane?.(id, 0, 0, 0, 0); return; }
        bridge.occludePane?.(id, Math.floor(rect.left), Math.floor(rect.top),
          Math.ceil(rect.right) - Math.floor(rect.left), Math.ceil(rect.bottom) - Math.floor(rect.top));
      };
      window.addEventListener("hickory:source-preview-bounds", occlude);
      bridge.sourceEdited.connect(edited);
      bridge.sourceBatchEdited?.connect(batchEdited);
      if (!bridge.sourceViewChanged) bridge.sourceSelectionChanged?.connect(selected);
      bridge.historyRequested?.connect(history);
      bridge.sourceFocused?.connect(focus);
      bridge.sourceCommandRequested?.connect(sourceCommand);
      bridge.saveRequested.connect(save);
      const sourceReading = () => readable() ? { revision, text, writable: allowed() && !buffer.saving } : undefined;
      const caretLanguage = attachDesktopCaretLanguage(bridge, id, buffer, () => languageRef.current, sourceReading);
      const hover = attachDesktopHover(bridge, id, buffer, () => languageRef.current, sourceReading);
      const references = attachDesktopFileReferences(bridge, id, buffer, sourceReading);
      const colors = attachDesktopSourceColors(bridge, id, buffer, () => languageRef.current, sourceReading);
      const inlays = attachDesktopInlayHints(bridge, id, buffer, () => languageRef.current, sourceReading,
        () => desktop.view, element.ownerDocument.documentElement);
      const diagnostics = attachDesktopDiagnostics(bridge, id, () => languageRef.current, sourceReading);
      bridge.sourceViewChanged?.connect(observeView);
      const unsubscribe = buffer.subscribe(() => { synchronize(); inlays?.refresh(); diagnostics?.(); });
      const update = () => { synchronize(); colors?.refresh(); inlays?.refresh(); diagnostics?.(); caretLanguage?.refresh(); hover?.refresh(); };
      refresh.current = update;
      const observer = new ResizeObserver(place);
      const stopReveal = onRevealLine(reveal);
      disconnect = () => {
        finishReview(false);
        window.removeEventListener("hickory:source-preview-bounds", occlude);
        stopReveal();
        if (desktopSources.get(buffer) === desktop) desktopSources.delete(buffer);
        observer.disconnect();
        window.removeEventListener("scroll", place, true);
        unsubscribe();
        if (refresh.current === update) refresh.current = undefined;
        caretLanguage?.dispose();
        hover?.dispose();
        colors?.dispose();
        references?.dispose();
        inlays?.dispose();
        bridge.sourceEdited.disconnect(edited);
        bridge.sourceBatchEdited?.disconnect(batchEdited);
        if (!bridge.sourceViewChanged) bridge.sourceSelectionChanged?.disconnect(selected);
        bridge.sourceViewChanged?.disconnect(observeView);
        bridge.historyRequested?.disconnect(history);
        bridge.sourceFocused?.disconnect(focus);
        bridge.sourceCommandRequested?.disconnect(sourceCommand);
        bridge.saveRequested.disconnect(save);
        bridge.closePane(id);
      };
      bridge.openPane(id, text, caret(text), true, usesLiteratePresentation(buffer), accepted => {
        if (disposed) { if (accepted) bridge.closePane(id); return; }
        window.clearTimeout(timer);
        if (!accepted || !element.isConnected) { disconnect(); setState("fallback"); return; }
        opened = true;
        desktopSources.set(buffer, desktop);
        setOverview(minimap);
        observer.observe(element);
        window.addEventListener("scroll", place, true);
        place();
        occlude();
        synchronize();
        colors?.refresh();
        diagnostics?.();
        reveal(buffer.file.path);
        if (bridge.openFind) attachFind(() => { bridge.openFind?.(id); return true; });
        if (bridge.requestCaretCompletion) {
          const action = () => !disposed && opened && !conflict && (bridge.requestCaretCompletion?.(id), true);
          openDesktopCompletion.set(buffer, action);
          const cleanup = disconnect;
          disconnect = () => {
            if (openDesktopCompletion.get(buffer) === action) openDesktopCompletion.delete(buffer);
            cleanup();
          };
        }
        if (bridge.requestCaretNavigation) {
          const command = (query: SemanticQuery, value = "") => {
            if (!disposed && opened && !conflict && !pending && lease.current?.() !== false) {
              bridge.requestCaretNavigation?.(id, query, value);
            }
          };
          semanticCommands.set(buffer, command);
          const cleanup = disconnect;
          disconnect = () => {
            if (semanticCommands.get(buffer) === command) semanticCommands.delete(buffer);
            cleanup();
          };
        }
        setState("ready");
      });
    }).catch(() => { if (!disposed) setState("fallback"); });
    return () => { disposed = true; window.clearTimeout(timer); disconnect(); };
  }, [buffer]);
  useLayoutEffect(() => { refresh.current?.(); });
  if (state === "fallback") return <WorkspaceDocument {...props} />;
  return <div className="document-body">
    <div className="editor-row">
      <div className="simple-rust-source-host" data-markdown={usesLiteratePresentation(buffer) || undefined} ref={placeholder}>
        {state === "opening" && <pre style={{ margin: 0, overflow: "hidden" }}>{buffer.text.slice(0, 32_768)}</pre>}
      </div>
      {overview ? <Minimap buffer={buffer} desktop={overview} /> : <div className="minimap" aria-hidden="true" />}
    </div>
    <WorkspaceMediaEmbeds buffer={buffer} />
    {state === "conflict" && <div role="status">The workspace source changed. Copy any unsaved text from this editor before reopening the file.</div>}
  </div>;
}

export function Document(props: WorkspaceDocumentProps) {
  if (desktopSource && !rustRoomLoading && !rustSourceLoading && !props.renderTools
    && !props.buffer.transient && !/\.csv$/i.test(props.buffer.file.path)) {
    return <DesktopSourcePane key={props.buffer.sourceId} {...props} />;
  }
  if (rustRoomLoading) return <RoomSourceChoice key={props.buffer.sourceId} {...props} />;
  if (!rustSourceLoading) return <WorkspaceDocument {...props} />;
  return <SourcePane key={props.buffer.sourceId} {...props} />;
}

const LOCAL_ROOM_MAX_BYTES = 4 * 1024 * 1024;
type RoomSource = { mode: "live"; modules: RustRoomModules } | { mode: "standalone"; modules: RustSourceModules };
const roomSourceChoice = new WeakMap<Buffer, RoomSource | null>();

function exceedsRoomSize(source: string): boolean {
  return source.length > LOCAL_ROOM_MAX_BYTES
    || source.length * 3 > LOCAL_ROOM_MAX_BYTES && new Blob([source]).size > LOCAL_ROOM_MAX_BYTES;
}

function RoomSourceChoice(props: WorkspaceDocumentProps) {
  const { buffer, renderTools } = props;
  const [choice] = useState<RoomSource | null>(() => {
    const prior = roomSourceChoice.get(buffer);
    if (prior !== undefined) return prior;
    if (!readyRustRoom || renderTools || !buffer.file.doc_id || buffer.transient || buffer.readonly
      || buffer.dirty || buffer.saving || !buffer.saveGuard) return null;
    return exceedsRoomSize(buffer.base)
      ? { mode: "standalone", modules: { host: readyRustRoom.host, open: readyRustRoom.openBuffer } }
      : { mode: "live", modules: readyRustRoom };
  });
  useLayoutEffect(() => { if (!roomSourceChoice.has(buffer)) roomSourceChoice.set(buffer, choice); }, [buffer, choice]);
  if (!choice) return <WorkspaceDocument {...props} />;
  if (choice.mode === "standalone") return <RustSourcePane {...props} modules={choice.modules} />;
  return <RustRoomPane {...props} modules={choice.modules} />;
}

// Prepare the workspace draft before mutating the native model. All ranges
// refer to the same source, including when the room sends one Yrs transaction.
function sourceAfterBatch(source: string, edits: readonly SourceReplacement[]): string | undefined {
  const parts: string[] = [];
  let end = 0;
  for (const edit of edits) {
    if (!Number.isSafeInteger(edit.start) || !Number.isSafeInteger(edit.end) ||
        edit.start < end || edit.end < edit.start || edit.end > source.length) return;
    parts.push(source.slice(end, edit.start), edit.text);
    end = edit.end;
  }
  parts.push(source.slice(end));
  try { return parts.join(""); }
  catch (error) {
    if (error instanceof RangeError) return;
    throw error;
  }
}

function openRustRoom(buffer: Buffer, modules: RustRoomModules, current: () => boolean) {
  const { file, namespace, base, saveGuard } = buffer;
  const { doc_id: documentId, path } = file;
  if (!documentId || !saveGuard || buffer.text !== base || /[\uD800-\uDFFF]/u.test(base)) throw new Error("The saved document is unavailable.");
  const id = documentId;
  const replica = modules.openReplica(new TextEncoder().encode(base));
  const endpoint = new URL("/api/ws", location.href);
  endpoint.protocol = endpoint.protocol === "https:" ? "wss:" : "ws:";
  endpoint.searchParams.set("doc", `doc:${id}`);
  let source = base;
  let admitted = false, synced = false, retired = false;
  let socketEpoch = 0;
  let confirmationEpoch = 0;
  let attempt = 0;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let disconnect = () => {};
  const owns = () => !retired && current() && buffer.file === file && file.path === path && file.doc_id === id && buffer.namespace === namespace
    && !buffer.resourceDeleted && !buffer.readonly && buffer.text === source;
  const writable = () => owns() && admitted && !buffer.saving;
  const setStatus = (status: string) => {
    if (status !== room.status) { room.status = status; buffer.publish(); }
  };
  async function observeDisk() {
    if (!owns() || !admitted || !buffer.dirty) return;
    const ticket = ++confirmationEpoch;
    const snapshot = source;
    const revision = buffer.sourceRevision;
    const observed = await api.doc(id).catch(() => undefined);
    if (!owns() || ticket !== confirmationEpoch || snapshot !== source || revision !== buffer.sourceRevision) return;
    if (observed && observed.id === id && observed.path === path && observed.source === snapshot && observed.save_guard) {
      buffer.base = snapshot;
      buffer.saveGuard = observed.save_guard;
      room.pending = false;
      setStatus(synced ? "Live room · saved" : "Live room · offline");
      buffer.publish();
      buffer.editorHistoryChanged();
    } else if (++attempt < 8 && synced) {
      timer = setTimeout(() => void observeDisk(), 400);
    } else setStatus("Live room · save unconfirmed");
  }
  function queueConfirmation() {
    confirmationEpoch++;
    clearTimeout(timer);
    attempt = 0;
    if (synced && buffer.dirty) timer = setTimeout(() => void observeDisk(), 900);
  }
  function acceptSource(next: string) {
    if (next === source || !owns()) return;
    const wasDirty = buffer.dirty;
    source = buffer.text = next;
    room.pending = true;
    buffer.sourceRevision++;
    setStatus(synced ? "Live room · writing" : "Live room · offline draft");
    buffer.publish();
    if (wasDirty !== buffer.dirty) buffer.editorHistoryChanged();
    queueConfirmation();
  }
  function acceptEdits(edits: readonly SourceReplacement[]) {
    let next = source;
    for (const { start, end, text } of edits) next = next.slice(0, start) + text + next.slice(end);
    acceptSource(next);
  }
  const unsubscribeRemote = replica.observeRemoteEdits(edits => {
    if (admitted && owns()) acceptEdits(edits);
  });
  const room = {
    status: "Live room · connecting",
    pending: false,
    surface: undefined as RustSurface | undefined,
    async confirm() {
      clearTimeout(timer);
      attempt = 0;
      await observeDisk();
    },
    close() {
      if (retired) return;
      retired = true;
      clearTimeout(timer);
      unsubscribe();
      unsubscribeRemote();
      disconnect();
      room.surface?.dispose();
      room.surface = undefined;
      replica.close();
      if (!buffer.dirty && buffer.liveRoom === room) buffer.liveRoom = undefined;
      else setStatus("Live room · draft retained");
    },
    writable,
    connection: {
      document: {
        snapshot: () => replica.snapshot(),
        initialCaret: () => buffer.caretOffset,
        replace(snapshot, range, text) {
          if (!writable() || !replica.replace(snapshot, range, text)) return false;
          buffer.caretOffset = range.start + text.length;
          acceptSource(source.slice(0, range.start) + text + source.slice(range.end));
          return true;
        },
        replaceMany(snapshot, edits) {
          if (!writable()) return false;
          const next = sourceAfterBatch(source, edits);
          if (next === undefined || !replica.replaceMany(snapshot, edits)) return false;
          acceptSource(next);
          return true;
        },
        localHistory: replica.localHistory && {
          canReplay: backward => writable() && replica.localHistory?.canReplay(backward) === true,
          replay(backward) {
            if (!writable()) return;
            const edits = replica.localHistory?.replay(backward);
            if (edits) acceptEdits(edits);
            return edits;
          },
        },
        observeRemote: listener => replica.observeRemote(listener),
        deferRemote: deferred => replica.deferRemote(deferred),
        publishCaret(snapshot, offset) {
          if (offset !== undefined && owns() && buffer.caretOffset !== offset) {
            buffer.caretOffset = offset;
            buffer.publish();
          }
          if (owns()) replica.publishCaret(snapshot, offset);
        },
        observeCarets: listener => replica.observeCarets(listener),
        remoteCarets: () => replica.remoteCarets(),
      } satisfies EditorDocument,
      currentText: () => source,
      close: () => room.close(),
    },
  };
  buffer.liveRoom = room;
  const unsubscribe = buffer.subscribe(() => {
    if (!owns()) room.close();
  });
  disconnect = modules.native.connectEditorRoom(replica, endpoint, state => {
    const ticket = ++socketEpoch;
    synced = state === "synced";
    if (!synced) {
      clearTimeout(timer);
      setStatus(state === "error" ? "Live room · unavailable"
        : state === "connecting" ? "Live room · connecting"
        : buffer.dirty ? "Live room · offline draft" : "Live room · offline");
      if (state === "error") admitted = false;
      return;
    }
    if (admitted) {
      setStatus(buffer.dirty ? "Live room · writing" : "Live room · saved");
      queueConfirmation();
      return;
    }
    void api.doc(id).then(observed => {
      if (!owns() || ticket !== socketEpoch) return;
      admitted = observed.id === id && observed.path === path && observed.source === base
        && observed.save_guard === saveGuard && buffer.saveGuard === saveGuard && replica.promoteSavedPreview();
      setStatus(admitted ? "Live room · saved" : "Live room · saved source changed");
    }, () => { if (owns() && ticket === socketEpoch) setStatus("Live room · authority unavailable"); });
  }, owns);
  return room;
}

const activeRooms = new WeakMap<Buffer, ReturnType<typeof openRustRoom>>();

import type { PatchSourceHost } from "../elements/patch/Editor";
import type { RustDiagram, RustEquation, RustPatch, RustTable, RustMark, RustRichItem, RustRichEntries, RustRichIndex, RustRichReply } from "./RustRichWorker";

const RustMermaidPanel = lazy(() => import("../components/DiagramPanel").then(module => ({ default: module.DiagramPanel })));
const RustGraphPanel = lazy(() => import("../components/graph/GraphEditorPanel"));
const RustPatchPanel = lazy(async () => {
  const { loadHickLang } = await import("../editor/hickLang");
  await loadHickLang();
  await import("../editor/rendered");
  return { default: (await import("../elements/patch/Editor")).PatchEditor };
});
const RustCodeModelPanel = lazy(() => import("../elements/diagram/view").then(module => ({ default: module.CodeModelDiagram })));

function RenderedRustDiagram({ span, buffer, surface, path, revision, source, opening }: {
  span: RustDiagram; buffer: Buffer; surface: RustSurface; path: string; revision: number; source: string; opening: boolean;
}) {
  const domId = `rust-diagram-${useId().replace(/[^a-zA-Z0-9-]/g, "-")}`;
  const sourceIdentity = useMemo(() => ({}), [revision]);
  const body = source.slice(span.contentFrom, span.contentTo);
  const current = () => surface.input.isConnected && buffer.file.path === path && buffer.sourceRevision === revision;
  const writable = () => current() && !opening && !surface.input.readOnly;
  const follow = (href: string) => { if (current()) openDiagramLocation(href, path, current); };
  const commit = (next: string) => writable() && surface.replaceMatches([{
    at: span.contentFrom, removed: body, inserted: body.includes("\r\n") ? next.replace(/\n/g, "\r\n") : next,
  }]);
  return <Suspense fallback={<p role="status">Loading diagram…</p>}>
    {span.renderer === "code-model"
      ? <RustCodeModelPanel path={path} script={body} captureSource={() => current} />
      : span.renderer === "graph"
      ? <RustGraphPanel source={body} sourceCurrent={current} sourceWritable={writable}
          sourceOwner={surface} sourceRevision={() => current() ? sourceIdentity : null}
          linkFor={href => workspaceLinkTarget(href, path) ? () => follow(href) : undefined}
          onCommit={commit} />
      : <RustMermaidPanel source={body} renderer={span.renderer} path={path} domId={domId} openLink={follow} systemAppearance />}
  </Suspense>;
}

type OpenRustTable = { item: RustTable; revision: number; line: number; y: number; text: string; source: string; path: string; opening: boolean };
type RustTableMode = "opening" | "exact" | "changed";
function renderRustEquation(node: HTMLElement, span: RustEquation) {
  return import("../editor/mathRender").then(({ renderMathInto }) => renderMathInto(node, span.source, span.display))
    .catch(() => { /* Leave the authored formula readable on a failed load. */ });
}

function RenderedRustEquation({ span }: { span: RustEquation }) {
  const target = useRef<HTMLDivElement>(null);
  useEffect(() => {
    if (target.current) void renderRustEquation(target.current, span);
  }, [span]);
  return <div ref={target} role="math" aria-label={span.source}>{span.source}</div>;
}

type EquationRect = ReturnType<RustSurface["inlineRect"]>;

function ProjectedRustEquation({ span, rect }: { span: RustEquation; rect: EquationRect }) {
  const target = useRef<HTMLSpanElement>(null);
  const [size, setSize] = useState<{ width: number; height: number }>();
  useEffect(() => {
    const node = target.current;
    if (!node) return;
    let live = true;
    const measure = () => {
      if (live && node.querySelector(".katex")) setSize({ width: node.offsetWidth, height: node.offsetHeight });
    };
    const observer = new ResizeObserver(measure);
    observer.observe(node);
    void renderRustEquation(node, span).then(measure);
    return () => { live = false; observer.disconnect(); };
  }, [span.source, span.display]);
  const scale = rect && size && size.width > 0 && size.height > 0
    ? Math.min(1, rect.width / size.width, (rect.height - 1) / size.height) : 0;
  return <span className={span.display ? "simple-rust-block-equation" : "simple-rust-inline-equation"} aria-hidden="true" data-equation={span.source}
    style={{ left: rect?.x, top: rect?.y, width: rect?.width, height: rect?.height,
      visibility: scale >= 0.85 ? "visible" : "hidden" }}>
    <span ref={target} style={{ transform: scale ? `scale(${scale})` : undefined }}>{span.source}</span>
  </span>;
}

function RustTablePopover({ buffer, surface, table, mode, update, close }: {
  buffer: Buffer; surface: RustSurface; table: OpenRustTable; mode: RustTableMode;
  update: (table: OpenRustTable) => void; close: () => void;
}) {
  const { item } = table;
  const document = buffer.file.doc_id;
  const formulaApi = useMemo(() => {
    if (mode !== "exact" || !item.attrs.id) return;
    const scope = { source: table.source, table: item.attrs.id, document };
    return {
      formulaLanguages: api.formulaLanguages,
      evaluateFormulas: (language: string, rows: string[][]) => api.evaluateFormulas(language, rows, scope),
      traceFormulas: (language: string, rows: string[][]) => api.traceFormulas(language, rows, scope),
    };
  }, [mode, item.attrs.id, table.source, document]);
  const [modules, setModules] = useState<CsvGridModules>();
  const [notice, setNotice] = useState("");
  useEffect(() => {
    let current = true;
    void loadRustTableGrid(item.markdown).then(result => { if (current) setModules(result); },
      () => { if (current) setNotice("The table preview could not load."); });
    return () => { current = false; };
  }, [item.markdown]);
  const current = () => buffer.file.path === table.path && buffer.sourceRevision === table.revision
    && buffer.text === table.source && surface.input.isConnected && buffer.text.slice(item.from, item.to) === table.text;
  const sourceCurrent = () => current() && mode === "exact" && !surface.input.readOnly;
  const opening = table.text.slice(0, item.contentFrom - item.from);
  const body = table.text.slice(opening.length);
  const prefix = item.markdown ? "" : body.match(/^\r?\n/)?.[0] ?? "";
  return <div className="simple-rust-equation-popover simple-rust-table-popover" role="dialog" aria-label="Table preview"
    data-above={table.y > surface.viewport.clientHeight / 2}>
    {(!current() || mode === "changed") && <p role="status">Table source changed. Reopen the current table to edit.</p>}
    {current() && mode === "opening" && <p role="status">Read-only preview while the full document is scanned.</p>}
    {notice && <p role="status">{notice}</p>}
    {modules && <CsvGrid modules={modules} embeddedControls="bounded" source={body.slice(prefix.length)} sourceCurrent={sourceCurrent}
      sourceIdentity={`${buffer.file.path}#table:${item.from}`}
      header={item.attrs.header !== "false"} delimiter={item.attrs.delimiter === "tab" ? "\t" : item.attrs.delimiter}
      language={mode === "exact" ? item.attrs.language : undefined} formulaApi={formulaApi}
      readOnlyMessage={mode === "exact" && current() ? undefined : null}
      formats={item.markdown ? undefined : item.attrs.formats ?? ""}
      onChange={!sourceCurrent() ? undefined : (next, formats = "") => {
        const head = formats === (item.attrs.formats ?? "") ? opening : tableOpeningWithFormats(opening, formats);
        const replacement = head + prefix + next;
        if (!sourceCurrent() || !surface.replaceMatch({ start: item.from, end: item.to }, table.text, replacement, false)) {
          setNotice("The table edit could not be applied to this revision.");
          return;
        }
        setNotice("");
        update({ ...table, text: replacement, revision: buffer.sourceRevision, source: buffer.text, opening: false,
          item: { ...item, to: item.from + replacement.length, contentFrom: item.from + head.length,
            attrs: { ...item.attrs, formats } } });
      }} />}
    <button type="button" disabled={!current() || mode === "changed"} onClick={() => {
      if (current() && mode !== "changed" && surface.selectRange({ start: item.from, end: item.to })) close();
    }}>Show table source</button>
    <button type="button" onClick={close}>Close table preview</button>
  </div>;
}

type RustVisibleRow = ReturnType<RustSurface["visibleRows"]>[number];
const richDecoder = new TextDecoder();

function firstRustEntry(starts: Uint32Array, from: number) {
  let at = 0, upper = starts.length;
  while (at < upper) {
    const mid = Math.floor((at + upper) / 2);
    if (starts[mid] < from) at = mid + 1;
    else upper = mid;
  }
  return at;
}

function decodeRustEntry<T>(entries: RustRichEntries, at: number): T {
  return JSON.parse(richDecoder.decode(entries.bytes.subarray(entries.offsets[at], entries.offsets[at + 1]))) as T;
}

// The worker index stays packed. Look up visible entries in the unchanged
// prefix and the shifted suffix without copying the complete index on input.
function richSourceChange(before: string, after: string) {
  let prefix = 0;
  let oldEnd = before.length, newEnd = after.length;
  const limit = Math.min(oldEnd, newEnd);
  const chunk = 4096;
  while (prefix + chunk <= limit && before.slice(prefix, prefix + chunk) === after.slice(prefix, prefix + chunk)) prefix += chunk;
  while (prefix < limit && before.charCodeAt(prefix) === after.charCodeAt(prefix)) prefix++;
  while (oldEnd - chunk >= prefix && newEnd - chunk >= prefix
    && before.slice(oldEnd - chunk, oldEnd) === after.slice(newEnd - chunk, newEnd)) {
    oldEnd -= chunk;
    newEnd -= chunk;
  }
  while (oldEnd > prefix && newEnd > prefix && before.charCodeAt(oldEnd - 1) === after.charCodeAt(newEnd - 1)) {
    oldEnd--;
    newEnd--;
  }
  return { prefix, oldEnd, delta: newEnd - oldEnd };
}

function visibleRustItems<T extends RustMark | RustRichItem>(
  rows: RustVisibleRow[], entries: RustRichEntries | undefined, clip?: Span,
  change?: ReturnType<typeof richSourceChange>,
) {
  if (!rows.length || !entries?.starts.length) return [];
  return rows.flatMap(row => {
    const start = Math.max(row.start, clip?.start ?? row.start);
    const end = Math.min(row.end, clip?.end ?? row.end);
    if (start >= end) return [];
    const items: T[] = [];
    const collect = (from: number, to: number, delta: number, bound: number) => {
      if (from >= to) return;
      for (let at = firstRustEntry(entries.starts, from); entries.starts[at] < to; at++) {
        const item = decodeRustEntry<T>(entries, at);
        if (item.to > bound) continue;
        if (delta) {
          item.from += delta;
          item.to += delta;
          if ("contentFrom" in item) item.contentFrom += delta;
          if ("contentTo" in item) item.contentTo += delta;
        }
        items.push(item);
      }
    };
    if (change) {
      collect(start, Math.min(end, change.prefix), 0, change.prefix);
      collect(Math.max(start - change.delta, change.oldEnd), end - change.delta, change.delta, Infinity);
    } else collect(start, end, 0, Infinity);
    return items.length === 0 ? [] : [{ ...row, items }];
  });
}

function hasExactRustTable(entries: RustRichEntries, expected: RustTable) {
  for (let at = firstRustEntry(entries.starts, expected.from); entries.starts[at] === expected.from; at++) {
    const item = decodeRustEntry<RustRichItem>(entries, at);
    if (item.kind === "table" && item.to === expected.to && item.contentFrom === expected.contentFrom &&
        item.markdown === expected.markdown) return true;
  }
  return false;
}

function RenderedRustPatch({ patch, buffer, surface, close }: {
  patch: RustPatch; buffer: Buffer; surface: RustSurface; close: () => void;
}) {
  const sourcePath = buffer.file.path;
  const initialText = useRef(buffer.text.slice(patch.contentFrom, patch.contentTo));
  const focusSource = useRef(close);
  focusSource.current = close;
  const host = useMemo<PatchSourceHost>(() => {
    const owns = () => surface.input.isConnected && buffer.file.path === sourcePath && !buffer.resourceDeleted;
    const writable = () => owns() && !buffer.readonly && !buffer.saving && !surface.input.readOnly && !surface.isComposing();
    return {
      patchId: patch.id,
      read: () => ({ text: buffer.text, revision: buffer.sourceRevision }),
      writable,
      prepare(before, next) {
        if (next === before.text) return () => writable() && buffer.sourceRevision === before.revision && buffer.text === before.text;
        const envelope = richSourceChange(before.text, next);
        const tearsCRLF = (text: string, at: number) => text[at - 1] === "\r" && text[at] === "\n";
        let start = Math.min(beforeSplitScalar(before.text, envelope.prefix), beforeSplitScalar(next, envelope.prefix));
        if (tearsCRLF(before.text, start) || tearsCRLF(next, start)) start--;
        let end = envelope.oldEnd;
        const nextEnd = end + envelope.delta;
        if (beforeSplitScalar(before.text, end) !== end || beforeSplitScalar(next, nextEnd) !== nextEnd ||
            tearsCRLF(before.text, end) || tearsCRLF(next, nextEnd)) end++;
        const change = { at: start, removed: before.text.slice(start, end), inserted: next.slice(start, end + envelope.delta) };
        return () => writable() && buffer.sourceRevision === before.revision && buffer.text === before.text &&
          surface.replaceMatches([change]);
      },
      reveal() {
        const revision = buffer.sourceRevision;
        void import("../editor/hickDoc").then(({ parseHickDoc }) => {
          if (!owns() || buffer.sourceRevision !== revision) return;
          const matching = parseHickDoc(buffer.text).blocks.find(block => block.name === "patch" && block.attrs.id === patch.id);
          if (matching) surface.selectRange({ start: matching.from, end: matching.to });
          focusSource.current();
        });
      },
    };
  }, [buffer, patch.id, sourcePath, surface]);
  return <Suspense fallback={<p role="status">Loading patch…</p>}>
    <RustPatchPanel slot={{ at: patch.from, text: initialText.current }}
      cx={{ view: null, docId: buffer.file.doc_id, path: sourcePath }} host={host} />
  </Suspense>;
}

type RustDiagnosticAction = {
  kind: "diagnostics";
  from: number;
  diagnostics: LspDiagnostic[];
};
type OpenRustDiagnostics = (trigger: HTMLButtonElement, action: RustDiagnosticAction, focus: boolean) => void;
type RustComparisonAction = {
  kind: "comparison";
  from: number;
  action: ReturnType<typeof useGitComparison>["actions"][number];
};
type RustRailRow = RustVisibleRow & { items: (RustRichItem | RustDiagnosticAction | RustComparisonAction)[] };

function RustRichRail({ buffer, surface, diagnostics, openDiagnostics, openDiagnosticOffset, comparisons, activeComparisonLine }: {
  buffer: Buffer; surface: RustSurface; diagnostics: ReadonlyMap<number, LspDiagnostic[]>;
  openDiagnostics: OpenRustDiagnostics; openDiagnosticOffset?: number;
  comparisons: ReadonlyMap<number, RustComparisonAction["action"]>;
  activeComparisonLine?: number;
}) {
  const { text, sourceRevision } = buffer;
  const { path } = buffer.file;
  const [reading, setReading] = useState<RustRichIndex & { revision: number; path: string; source: string; opening: boolean; paragraphs?: Span[] }>();
  const [viewportRows, setViewportRows] = useState<{ revision: number; path: string; opening: boolean; rows: RustVisibleRow[];
    visible: RustRailRow[];
    equations: { span: RustEquation; rect: EquationRect }[];
    marks: { span: RustMark; rect: NonNullable<EquationRect> }[] }>();
  const [panel, setPanel] = useState<{ anchor: number; selected?: number; revision: number }>();
  const [table, setTable] = useState<OpenRustTable>();
  const [patch, setPatch] = useState<{ item: RustPatch; line: number; y: number; path: string }>();
  useEffect(() => {
    if (!/\.(md|markdown)$/i.test(path)) return;
    let retired = false;
    let worker: Worker | undefined;
    const timer = setTimeout(() => {
      try { worker = new Worker(new URL("./RustRichWorker.ts", import.meta.url), { type: "module" }); }
      catch { return; }
      const prose = surface.softWrap === "prose";
      const finish = () => { worker?.terminate(); worker = undefined; };
      worker.onerror = finish;
      worker.onmessage = ({ data }: MessageEvent<RustRichReply>) => {
        if (retired || buffer.file.path !== path || buffer.sourceRevision !== sourceRevision || buffer.text !== text) {
          finish();
          return;
        }
        if (data.kind === "opening" || data.kind === "index") {
          setReading(previous => data.kind === "opening" && previous?.path === path
            ? previous : { ...data.index, revision: sourceRevision, path, source: text, opening: data.kind === "opening" });
          if (data.kind === "index" && !prose) finish();
        } else {
          finish();
          if (!data.paragraphs) return;
          surface.setProseParagraphs(data.paragraphs);
          // The same previews need new geometry after the native field reflows.
          setReading(current => current?.revision === sourceRevision && current.path === path
            ? { ...current, paragraphs: data.paragraphs } : current);
        }
      };
      worker.postMessage({ source: text, prose });
    }, 70);
    return () => { retired = true; clearTimeout(timer); worker?.terminate(); };
  }, [buffer, path, text, sourceRevision]);
  useLayoutEffect(() => {
    const current = reading?.path === path ? reading : undefined;
    const stale = current != null && current.revision !== sourceRevision;
    const change = stale ? richSourceChange(current.source, text) : undefined;
    if (!table && !patch && !diagnostics.size && !comparisons.size && !current?.items.starts.length && !current?.inlines.starts.length && !current?.marks.starts.length) {
      setViewportRows(undefined);
      return;
    }
    const viewport = surface.viewport;
    let pending = 0;
    const measure = () => {
      pending = 0;
      const rows = surface.visibleRows();
      const authored = visibleRustItems<RustRichItem>(rows, current?.items, undefined, change);
      const offsets = surface.visiblePreviewOffsets();
      if (offsets) authored.push(...visibleRustItems<RustEquation>(rows, current?.inlines, offsets, change));
      const byVisualRow = new Map<number, RustRailRow>();
      for (const { items, ...row } of authored) {
        for (const item of items) {
          const y = surface.sourceY(item.from);
          if (y === undefined || y >= viewport.clientHeight) continue;
          const shared = byVisualRow.get(y);
          if (shared) shared.items.push(item);
          else byVisualRow.set(y, { ...row, y, items: [item] });
        }
      }
      // Keep the existing row trigger when a diagnostic arrives beside a preview.
      for (const row of byVisualRow.values()) row.items.sort((a, b) => a.from - b.from);
      if (!surface.isComposing()) for (const row of rows) {
        for (const diagnostic of diagnostics.get(row.line) ?? []) {
          const from = surface.offsetAt(diagnostic.range.start);
          const end = surface.offsetAt(diagnostic.range.end);
          if (from === undefined || end === undefined || from > end ||
            beforeSplitScalar(text, from) !== from || beforeSplitScalar(text, end) !== end) continue;
          const y = surface.sourceY(from);
          if (y === undefined || y < 0 || y + 18 > viewport.clientHeight) continue;
          let projected = byVisualRow.get(y);
          if (!projected) {
            projected = { ...row, y, items: [] };
            byVisualRow.set(y, projected);
          }
          const action = projected.items.find(item => item.kind === "diagnostics");
          if (action) action.diagnostics.push(diagnostic);
          else projected.items.push({ kind: "diagnostics", from, diagnostics: [diagnostic] });
        }
      }
      for (const row of rows) {
        const action = comparisons.get(row.line);
        if (!action) continue;
        const from = surface.offsetAt({line: row.line, character: 0});
        if (from === undefined) continue;
        const y = surface.sourceY(from);
        if (y === undefined || y < 0 || y + 18 > viewport.clientHeight) continue;
        const item: RustComparisonAction = {kind: "comparison", from, action};
        const existing = byVisualRow.get(y);
        if (existing) existing.items.push(item);
        else byVisualRow.set(y, {...row, y, items: [item]});
      }
      const visible = [...byVisualRow.values()].sort((a, b) => a.y - b.y);
      const equations = authored.flatMap(({ items }) => items.flatMap(span => {
        if (span.kind !== "equation") return [];
        const range = { start: span.from, end: span.to };
        const rect = span.display ? surface.blockRect(range) : surface.inlineRect(range);
        return rect ? [{ span, rect }] : [];
      }));
      const marks = (offsets ? visibleRustItems<RustMark>(rows, current?.marks, offsets, change) : []).flatMap(({ items }) => items.flatMap(span => {
        if (span.href && stale) return [];
        const rect = surface.inlineRect({ start: span.from, end: span.to });
        return rect ? [{ span, rect }] : [];
      }));
      setViewportRows({ revision: sourceRevision, path, opening: stale || current?.opening === true, rows, visible, equations, marks });
    };
    const onViewport = () => { if (!pending) pending = requestAnimationFrame(measure); };
    const observer = new ResizeObserver(onViewport);
    observer.observe(viewport);
    viewport.addEventListener("scroll", onViewport, { passive: true });
    const events = ["select", "selectionchange", "keyup", "pointerup", "focus", "blur", "scroll", "compositionstart", "compositionend"];
    for (const event of events) surface.input.addEventListener(event, onViewport);
    const forgetPresence = surface.observePresence(onViewport);
    measure();
    return () => {
      cancelAnimationFrame(pending);
      observer.disconnect();
      viewport.removeEventListener("scroll", onViewport);
      for (const event of events) surface.input.removeEventListener(event, onViewport);
      forgetPresence?.();
    };
  }, [reading, path, sourceRevision, surface, table?.item.from, patch?.item.from, diagnostics, comparisons, text]);
  const layout = viewportRows?.revision === sourceRevision && viewportRows.path === path ? viewportRows : undefined;
  const rows = layout?.rows ?? [];
  useEffect(() => {
    if (layout?.opening || !layout?.marks.some(({ span }) => span.href)) return;
    function follow(offset: number | undefined, event: Event) {
      if (offset === undefined || buffer.sourceRevision !== sourceRevision || buffer.text !== text ||
          buffer.file.path !== path || currentRustSource(buffer)?.surface !== surface || surface.isComposing()) return;
      const link = layout?.marks.find(({ span }) => span.href && span.from <= offset && offset < span.to)?.span;
      const target = link?.href && workspaceLinkTarget(link.href, path);
      if (!target) return;
      event.preventDefault();
      event.stopImmediatePropagation();
      openFileLink(target.path, target.line);
    }
    function pointer(event: MouseEvent) {
      if (event.button === 0 && (event.type === "dblclick" || event.metaKey || event.ctrlKey))
        follow(surface.sourceOffsetAtPoint(event.clientX, event.clientY), event);
    }
    function key(event: KeyboardEvent) {
      if (event.key !== "Enter" || !event.shiftKey || !(event.metaKey || event.ctrlKey) || event.isComposing) return;
      const { start, end } = surface.selection();
      if (start === end) follow(start, event);
    }
    surface.input.addEventListener("pointerdown", pointer, true);
    surface.input.addEventListener("dblclick", pointer, true);
    surface.input.addEventListener("keydown", key, true);
    return () => {
      surface.input.removeEventListener("pointerdown", pointer, true);
      surface.input.removeEventListener("dblclick", pointer, true);
      surface.input.removeEventListener("keydown", key, true);
    };
  }, [layout, buffer, sourceRevision, text, path, surface]);
  const exactIndex = reading?.revision === table?.revision && reading?.path === table?.path && !reading?.opening
    ? reading : undefined;
  const tableMode: RustTableMode = !table?.opening ? "exact" : !exactIndex ? "opening"
    : hasExactRustTable(exactIndex.items, table.item) ? "exact" : "changed";
  if (!layout?.visible.length && !layout?.marks.length && !table && !patch) return null;
  const close = () => { setPanel(undefined); setTable(undefined); setPatch(undefined); surface.input.focus({ preventScroll: true }); };
  const openTable = (item: RustTable, row: { line: number; y: number }) => {
    setPanel(undefined);
    setTable({ item, line: row.line, y: row.y, text: text.slice(item.from, item.to), revision: sourceRevision,
      source: text, path, opening: layout?.opening === true });
  };
  const openPatch = (item: RustPatch, row: { line: number; y: number }) => {
    if (layout?.opening || buffer.sourceRevision !== sourceRevision || buffer.file.path !== path) return;
    setPanel(undefined);
    setPatch({ item, line: row.line, y: row.y, path });
  };
  return <div className="simple-rust-equation-rail" onKeyDown={event => {
    if (event.key === "Escape" && !event.defaultPrevented && (panel || table || patch)) { event.stopPropagation(); close(); }
  }}>
    {layout?.marks.map(({ span, rect }) =>
      <span key={span.from} aria-hidden="true" className="simple-rust-mark" data-style={span.style}
        style={{ left: rect.x, top: rect.y, width: rect.width, height: rect.height }}>{text.slice(span.contentFrom, span.contentTo)}</span>)}
    {layout?.equations.map(({ span, rect }, index) =>
      <ProjectedRustEquation key={JSON.stringify([index, span.source, span.display])} span={span} rect={rect} />)}
    {layout?.visible.map(row => {
      const first = row.items[0];
      const open = panel?.anchor === first.from && panel.revision === sourceRevision ? panel : undefined;
      const span = row.items.find(item => item.kind !== "diagnostics" && item.kind !== "comparison" && item.from === open?.selected);
      const multiple = row.items.length > 1;
      const diagnostic = row.items.find(item => item.kind === "diagnostics");
      const patchOpen = row.items.some(item => item.kind === "patch" && item.id === patch?.item.id);
      const diagnosticOpen = diagnostic !== undefined && diagnostic.from === openDiagnosticOffset;
      const comparison = row.items.some(item => item.kind === "comparison");
      const label = multiple
        ? diagnostic || comparison ? "More gutter actions" : row.items.every(item => item.kind === "equation") ? "Equations" : "Document previews"
        : first.kind === "diagnostics" ? "Diagnostics" : `Preview ${first.kind}`;
      const activateDiagnostics = (trigger: HTMLButtonElement, action: RustDiagnosticAction, focus: boolean) => {
        setPanel(undefined);
        setTable(undefined);
        setPatch(undefined);
        openDiagnostics(trigger, action, focus);
      };
      return <div className="simple-rust-equation-row" key={first.from} style={{ top: row.y }}>
        <button type="button" aria-expanded={!!open || table?.line === row.line || patchOpen || diagnosticOpen || (comparison && activeComparisonLine === row.line)}
          style={{color: !multiple && first.kind === "comparison" ? first.action.tone : undefined}}
          aria-label={!multiple && first.kind === "comparison" ? first.action.label : `${label} on line ${row.line + 1}`}
          onPointerDown={event => { if (diagnostic || comparison || first.kind === "patch") event.preventDefault(); }}
          onClick={event => {
            if (open || table?.line === row.line || patchOpen) { close(); return; }
            setTable(undefined);
            setPatch(undefined);
            if (diagnostic && (!multiple || diagnosticOpen)) activateDiagnostics(event.currentTarget, diagnostic, event.detail === 0);
            else if (!multiple && first.kind === "comparison") first.action.run(event.currentTarget, event.detail === 0);
            else if (!multiple && first.kind === "table") openTable(first, row);
            else if (!multiple && first.kind === "patch") openPatch(first, row);
            else setPanel({ anchor: first.from, selected: multiple ? undefined : first.from, revision: sourceRevision });
          }}>
          {multiple ? "⋯" : first.kind === "comparison" ? first.action.glyph : first.kind === "table" ? "▦" : first.kind === "diagram" ? "◈" : first.kind === "patch" ? "±" : first.kind === "diagnostics" ? "!" : "∑"}
        </button>
        {open && <div className={span?.kind === "diagram" ? "simple-rust-equation-popover simple-rust-table-popover" : "simple-rust-equation-popover"}
          role="dialog" aria-label={multiple ? label : first.kind === "diagram" ? "Diagram preview" : "Equations"}
          data-above={row.y > surface.viewport.clientHeight / 2}>
          {multiple && <div className="simple-rust-equation-choices">{row.items.map((item, index) =>
            <button type="button" key={`${item.kind}:${item.from}`}
              aria-label={item.kind === "comparison" ? item.action.label : item.kind === "diagnostics" ? "Diagnostics" : `Preview ${item.kind} ${index + 1}`}
              aria-pressed={item.kind !== "diagnostics" && item.kind !== "comparison" && item.from === open.selected}
              onPointerDown={event => { if (item.kind === "diagnostics" || item.kind === "comparison") event.preventDefault(); }}
              onClick={event => {
                if (item.kind === "diagnostics") {
                  const trigger = event.currentTarget.closest(".simple-rust-equation-row")?.querySelector("button");
                  if (trigger) activateDiagnostics(trigger, item, event.detail === 0);
                } else if (item.kind === "comparison") {
                  const trigger = event.currentTarget.closest(".simple-rust-equation-row")?.querySelector("button");
                  if (trigger) item.action.run(trigger, event.detail === 0);
                  setPanel(undefined);
                } else if (item.kind === "table") openTable(item, row);
                else if (item.kind === "patch") openPatch(item, row);
                else setPanel({ ...open, selected: item.from });
              }}>
              {item.kind === "comparison" ? item.action.glyph : item.kind === "table" ? "▦" : item.kind === "diagram" ? "◈" : item.kind === "patch" ? "±" : item.kind === "diagnostics" ? "!" : "∑"}</button>)}</div>}
          {span?.kind === "diagram" && <>
            <RenderedRustDiagram key={`${sourceRevision}:${span.from}`} span={span} buffer={buffer} surface={surface}
              path={path} revision={sourceRevision} source={text} opening={layout?.opening === true} />
            <button type="button" onClick={() => {
              if (buffer.file.path !== path || buffer.sourceRevision !== sourceRevision ||
                !surface.selectRange({ start: span.from, end: span.to })) return;
              close();
            }}>Show diagram source</button>
          </>}
          {span?.kind === "equation" && <>
            <RenderedRustEquation key={span.from} span={span} />
            <button type="button" onClick={() => {
              if (buffer.sourceRevision !== sourceRevision || !surface.selectRange({ start: span.from, end: span.to })) return;
              close();
            }}>Show equation source</button>
          </>}
        </div>}
      </div>;
    })}
    {patch?.path === path && <div className="simple-rust-equation-row"
      style={{ top: rows.find(row => row.line === patch.line)?.y ?? patch.y }}>
      <div className="simple-rust-equation-popover simple-rust-table-popover" role="dialog" aria-label="Patch preview"
        data-above={patch.y > surface.viewport.clientHeight / 2}>
        <button type="button" aria-label="Close patch preview" onClick={close}>×</button>
        <RenderedRustPatch key={patch.item.id} patch={patch.item} buffer={buffer} surface={surface} close={close} />
      </div>
    </div>}
    {table && <div className="simple-rust-equation-row" style={{ top: rows.find(row => row.line === table.line)?.y ?? table.y }}>
      <RustTablePopover buffer={buffer} surface={surface} table={table} mode={tableMode} update={setTable} close={close} />
    </div>}
  </div>;
}

function configureRustSourceWrap(surface: RustSurface, buffer: Buffer) {
  const wrap = new URLSearchParams(surface.input.ownerDocument.defaultView?.location.search).get("source-wrap");
  if (wrap === "prose" || wrap === "code") surface.setSoftWrap(wrap);
  else if (usesLiteratePresentation(buffer)) surface.setSoftWrap("prose");
}

function RustRoomPane({ buffer, current, modules, ...props }: WorkspaceDocumentProps & { modules: RustRoomModules }) {
  useSyncExternalStore(buffer.subscribe, buffer.snapshot);
  const owner = useRef(current);
  owner.current = current;
  const host = useRef<HTMLDivElement>(null);
  const mounted = useRef<{ room: ReturnType<typeof openRustRoom>; pane: RustPane } | undefined>(undefined);
  const [failed, setFailed] = useState(false);
  const [active, setActive] = useState<RustPane>();
  useLayoutEffect(() => {
    if (!host.current) return;
    const lease = () => owner.current?.() !== false;
    let room = activeRooms.get(buffer);
    try {
      if (!room || buffer.liveRoom !== room) {
        room = openRustRoom(buffer, modules, lease);
        activeRooms.set(buffer, room);
      }
      const session = room;
      const surface = session.surface;
      const editor = surface ?? modules.host.createRustEditorSurface(host.current, session.connection.document,
        buffer.file.path, !session.writable(), undefined, buffer.editorHistoryChanged);
      if (surface) {
        surface.update(buffer.file.path, !session.writable());
        surface.attach(host.current);
      } else {
        configureRustSourceWrap(editor, buffer);
        session.surface = editor;
      }
      const pane = { surface: editor, connection: session.connection, current: lease, setLease() {} };
      mounted.current = { room: session, pane };
      activeRustSources.set(buffer, pane);
      setActive(pane);
      return () => {
        mounted.current = undefined;
        if (activeRustSources.get(buffer) === pane) activeRustSources.delete(buffer);
        if (session.surface !== editor || editor.detach()) return;
        editor.dispose();
        session.surface = undefined;
      };
    } catch {
      room?.close();
      setFailed(true);
    }
  }, [buffer, modules]);
  useLayoutEffect(() => {
    const held = mounted.current;
    held?.pane.surface.update(buffer.file.path, !held.room.writable());
  });
  return failed ? <WorkspaceDocument buffer={buffer} current={current} {...props} />
    : <RustDocumentBody buffer={buffer} host={host} active={active} />;
}

// Choose as soon as readable source arrives, even before the file tree can
// confirm ownership. Buffer.readonly keeps that observation read-only.
// Keep the first surface selected for this buffer if WASM arrives late.
const rustSourceChoice = new WeakMap<Buffer, RustSourceModules | null>();

function SourcePane(props: WorkspaceDocumentProps) {
  const { buffer, renderTools } = props;
  const [modules] = useState(() => {
    const prior = rustSourceChoice.get(buffer);
    if (prior !== undefined) return prior;
    if (renderTools || buffer.transient || /\.csv$/i.test(buffer.file.path)) return null;
    return readyRustSource ?? null;
  });
  useLayoutEffect(() => {
    if (!rustSourceChoice.has(buffer)) rustSourceChoice.set(buffer, modules);
  }, [buffer, modules]);
  return modules ? <RustSourcePane {...props} modules={modules} /> : <WorkspaceDocument {...props} />;
}

type RustSurface = ReturnType<RustSourceHost["createRustEditorSurface"]>;
type RustConnection = { document: EditorDocument; currentText: () => string; close: () => void };
type RustPane = {
  surface: RustSurface;
  connection: RustConnection;
  current: () => boolean;
  setLease: (lease: () => boolean) => void;
};
const activeRustSources = new WeakMap<Buffer, RustPane>();

function currentRustSource(buffer: Buffer): RustPane | undefined {
  const pane = activeRustSources.get(buffer);
  if (pane?.current() && pane.surface.input.isConnected && pane.connection.currentText() === buffer.text) return pane;
}
type SourceIdentity = { text: string; path: string; namespace: string };
type SuspendedSource = SourceIdentity & { pane: RustPane; stop: () => void };
type SavedRustView = SourceIdentity & { state: NonNullable<ReturnType<RustSurface["session"]>>; stop: () => void };
const suspendedRustSources = new Map<Buffer, SuspendedSource>();
const evictedRustViews = new WeakMap<Buffer, SavedRustView>();

function rememberRustView(buffer: Buffer, identity: SourceIdentity, state: SavedRustView["state"]) {
  const entry: SavedRustView = { text: identity.text, path: identity.path, namespace: identity.namespace, state,
    stop: buffer.subscribe(() => {
      if (rustSourceMatches(buffer, entry)) return;
      if (evictedRustViews.get(buffer) === entry) evictedRustViews.delete(buffer);
      entry.stop();
    }),
  };
  evictedRustViews.get(buffer)?.stop();
  evictedRustViews.set(buffer, entry);
}

function discardSuspendedSource(buffer: Buffer, entry: SuspendedSource, remember = false) {
  if (suspendedRustSources.get(buffer) !== entry) return;
  suspendedRustSources.delete(buffer);
  entry.stop();
  if (remember && rustSourceMatches(buffer, entry)) {
    const state = entry.pane.surface.session();
    if (state) rememberRustView(buffer, entry, state);
  }
  entry.pane.surface.dispose();
  entry.pane.connection.close();
}

function rustSourceMatches(buffer: Buffer, entry: SourceIdentity) {
  return !buffer.closedSavedPlainSource && !buffer.resourceDeleted && buffer.text === entry.text
    && buffer.file.path === entry.path && buffer.namespace === entry.namespace;
}

function suspendRustSource(buffer: Buffer, pane: RustPane): boolean {
  if (buffer.closedSavedPlainSource || buffer.resourceDeleted || pane.connection.currentText() !== buffer.text
    || !pane.surface.detach()) return false;
  const previous = suspendedRustSources.get(buffer);
  if (previous) discardSuspendedSource(buffer, previous);
  const entry: SuspendedSource = { pane, text: buffer.text, path: buffer.file.path, namespace: buffer.namespace,
    stop: buffer.subscribe(() => { if (!rustSourceMatches(buffer, entry)) discardSuspendedSource(buffer, entry); }) };
  suspendedRustSources.set(buffer, entry);

  // Keep at most two inactive panes. A single recently viewed oversized
  // file can be retained without keeping other oversized copies beside it.
  let length = [...suspendedRustSources.values()].reduce((units, source) => units + source.text.length, 0);
  while (suspendedRustSources.size > 2 || (suspendedRustSources.size > 1 && length > 8_000_000)) {
    const oldest = suspendedRustSources.entries().next().value;
    if (!oldest) break;
    length -= oldest[1].text.length;
    discardSuspendedSource(...oldest, true);
  }
  return true;
}

function takeSuspendedRustSource(buffer: Buffer): RustPane | undefined {
  const entry = suspendedRustSources.get(buffer);
  if (!entry) return;
  if (!rustSourceMatches(buffer, entry)) { discardSuspendedSource(buffer, entry); return; }
  suspendedRustSources.delete(buffer);
  entry.stop();
  return entry.pane;
}

function mountRustSource(buffer: Buffer, modules: RustSourceModules, parent: HTMLElement, current: () => boolean,
  prepared?: EditorBuffer): RustPane {
  const readOnly = buffer.readonly || buffer.resourceDeleted || !current();
  const existing = takeSuspendedRustSource(buffer);
  if (existing) {
    prepared?.close();
    existing.setLease(current);
    existing.surface.update(buffer.file.path, readOnly);
    existing.surface.attach(parent);
    return existing;
  }
  let lease = current;
  const connection = connectRustWorkspaceSource(modules, buffer, () => lease(), prepared);
  try {
    const view = evictedRustViews.get(buffer);
    if (view) { evictedRustViews.delete(buffer); view.stop(); }
    const session = view && rustSourceMatches(buffer, view) ? view.state : undefined;
    const surface = modules.host.createRustEditorSurface(parent, connection.document, buffer.file.path, readOnly,
      session, buffer.editorHistoryChanged);
    configureRustSourceWrap(surface, buffer);
    return { surface, connection, current: () => lease(), setLease(next) { lease = next; } };
  } catch (error) {
    connection.close();
    throw error;
  }
}

const RUST_SOURCE_WORKER_MIN_UNITS = 1_000_000;

function RustSourcePane(props: WorkspaceDocumentProps & { modules: RustSourceModules }) {
  const { buffer, current, modules } = props;
  useSyncExternalStore(buffer.subscribe, buffer.snapshot);
  const currentLease = useRef(current);
  currentLease.current = current;
  const host = useRef<HTMLDivElement>(null);
  const [active, setActive] = useState<RustPane>();
  const [failed, setFailed] = useState(false);
  useLayoutEffect(() => {
    const element = host.current;
    if (!element) return;
    const isCurrent = () => currentLease.current?.() ?? true;
    let disposePane: (() => void) | undefined;
    function fallback() {
      rustSourceChoice.set(buffer, null);
      setFailed(true);
    }
    function mount(parent: HTMLElement, prepared?: EditorBuffer) {
      try {
        disposePane = attach(parent, prepared);
      } catch {
        fallback();
      }
    }
    function attach(parent: HTMLElement, prepared?: EditorBuffer) {
      const pane = mountRustSource(buffer, modules, parent, isCurrent, prepared);
      setActive(pane);
      activeRustSources.set(buffer, pane);
      buffer.editorHistoryChanged();
      return () => {
        if (activeRustSources.get(buffer) === pane) activeRustSources.delete(buffer);
        pane.setLease(() => false);
        if (isCurrent() && suspendRustSource(buffer, pane)) return;
        pane.surface.dispose();
        pane.connection.close();
      };
    }
    let worker: Worker | undefined;
    function stopWorker() {
      worker?.terminate();
      worker = undefined;
    }
    const suspended = suspendedRustSources.get(buffer);
    if (buffer.text.length < RUST_SOURCE_WORKER_MIN_UNITS || suspended && rustSourceMatches(buffer, suspended)) {
      mount(element);
    } else {
      let requested = buffer.text;
      try {
        const pending = new Worker(new URL("./RustSourceOpenWorker.ts", import.meta.url), { type: "module" });
        worker = pending;
        pending.onmessage = async (event: MessageEvent<Uint8Array | null>) => {
          if (worker !== pending) return;
          const snapshot = requested;
          const cancelled = () => worker !== pending || buffer.text !== snapshot;
          let prepared: EditorBuffer | undefined;
          try {
            if (event.data) prepared = await modules.open.incremental(event.data, cancelled);
          } catch {
            // Failure is handled below after checking the opening still owns this draft.
          }
          if (cancelled()) {
            prepared?.close();
            if (worker === pending) {
              requested = buffer.text;
              pending.postMessage(requested);
            }
            return;
          }
          stopWorker();
          if (prepared) mount(element, prepared);
          else fallback();
        };
        pending.onerror = event => {
          event.preventDefault();
          if (worker !== pending) return;
          stopWorker();
          mount(element);
        };
        pending.postMessage(requested);
      } catch {
        stopWorker();
        mount(element);
      }
    }
    return () => {
      stopWorker();
      disposePane?.();
    };
  }, [modules, buffer]);
  useLayoutEffect(() => {
    active?.surface.update(buffer.file.path, buffer.readonly || buffer.resourceDeleted || current?.() === false);
  });
  return failed ? <WorkspaceDocument {...props} /> : <RustDocumentBody buffer={buffer} host={host} active={active}
    openingText={active ? undefined : buffer.text.slice(0, 32_768)} />;
}

type RustOccurrence = Span & { kind: "read" | "write" | "text" };

function RustOccurrences({ buffer, pane }: { buffer: Buffer; pane: RustPane }) {
  const { client, ready, uri } = useSimpleLanguage(buffer);
  const rail = useRef<HTMLDivElement>(null);
  const { text, sourceRevision, namespace } = buffer;
  const path = buffer.file.path;
  useLayoutEffect(() => {
    const layer = rail.current;
    if (!client || !ready || !layer || !sameDocumentUri(uri, documentUri(path)) || buffer.resourceDeleted || buffer.transient) return;
    const { surface } = pane;
    const { input, viewport } = surface;
    const window = input.ownerDocument.defaultView;
    if (!window) return;
    let disposed = false;
    let caret: number | undefined;
    let marks: RustOccurrence[] = [];
    let timer: ReturnType<typeof setTimeout> | undefined;
    let frame = 0;
    let request = 0;
    const activeCaret = () => {
      if (disposed || currentRustSource(buffer) !== pane || input.ownerDocument.activeElement !== input || surface.isComposing()
        || buffer.sourceRevision !== sourceRevision || buffer.file.path !== path || buffer.namespace !== namespace
        || buffer.resourceDeleted) return;
      const selection = surface.selection();
      if (selection.start === selection.end) return selection.start;
    };
    function paint() {
      frame = 0;
      const visible = surface.visiblePreviewOffsets();
      const elements: HTMLSpanElement[] = [];
      if (visible && caret !== undefined && activeCaret() === caret) {
        for (const mark of marks) {
          if (mark.start < visible.start || mark.end > visible.end) continue;
          const rect = surface.occurrenceRect(mark);
          if (!rect) continue;
          const element = input.ownerDocument.createElement("span");
          element.dataset.kind = mark.kind;
          element.dataset.from = String(mark.start);
          element.dataset.to = String(mark.end);
          Object.assign(element.style, { left: `${rect.x}px`, top: `${rect.y}px`, width: `${rect.width}px`, height: `${rect.height}px` });
          elements.push(element);
        }
      }
      layer!.replaceChildren(...elements);
    }
    const schedulePaint = () => { if (!frame) frame = window.requestAnimationFrame(paint); };
    function refresh() {
      const next = activeCaret();
      if (next === caret) return;
      caret = next;
      clearTimeout(timer);
      marks = [];
      layer!.replaceChildren();
      const ticket = ++request;
      if (next === undefined) return;
      timer = setTimeout(async () => {
        const position = surface.position();
        if (!position || activeCaret() !== next || request !== ticket) return;
        const highlights = await client!.documentHighlight(uri, position).catch(() => []);
        if (activeCaret() !== next || request !== ticket) return;
        for (const { range, kind } of highlights) {
          const start = surface.offsetAt(range.start), end = surface.offsetAt(range.end);
          if (start === undefined || end === undefined || start >= end
            || beforeSplitScalar(text, start) !== start || beforeSplitScalar(text, end) !== end) continue;
          marks.push({ start, end, kind: kind === 3 ? "write" : kind === 2 ? "read" : "text" });
        }
        marks.sort((left, right) => left.start - right.start);
        schedulePaint();
      }, 90);
    }
    function move(event: KeyboardEvent) {
      if (!event.altKey || !(event.metaKey || event.ctrlKey) || event.shiftKey || event.isComposing) return;
      const down = event.key === "ArrowDown";
      if (!down && event.key !== "ArrowUp") return;
      if (caret === undefined || activeCaret() !== caret) return;
      const here = caret;
      const other = marks.filter(({ start, end }) => here < start || here >= end);
      if (!down) other.reverse();
      const target = other.find(({ start }) => down ? start > here : start < here) ?? other[0];
      if (!target || !surface.selectRange({ start: target.start, end: target.start })) return;
      event.preventDefault();
      event.stopImmediatePropagation();
      refresh();
    }
    const caretEvents = ["focus", "blur", "select", "selectionchange", "keyup", "pointerup", "compositionstart", "compositionend"];
    for (const event of caretEvents) input.addEventListener(event, refresh);
    input.addEventListener("keydown", move, true);
    input.addEventListener("scroll", schedulePaint, { passive: true });
    viewport.addEventListener("scroll", schedulePaint, { passive: true });
    const observer = new ResizeObserver(schedulePaint);
    observer.observe(viewport);
    const stopCapabilities = client.onServerCapabilities(() => {
      if (activeCaret() === undefined) return;
      caret = undefined;
      refresh();
    });
    refresh();
    return () => {
      disposed = true;
      clearTimeout(timer);
      window.cancelAnimationFrame(frame);
      for (const event of caretEvents) input.removeEventListener(event, refresh);
      input.removeEventListener("keydown", move, true);
      input.removeEventListener("scroll", schedulePaint);
      viewport.removeEventListener("scroll", schedulePaint);
      observer.disconnect();
      stopCapabilities();
      layer.replaceChildren();
    };
  }, [buffer, pane, client, ready, uri, path, namespace, sourceRevision, text, buffer.resourceDeleted]);
  return <div className="simple-rust-occurrences" ref={rail} aria-hidden="true" />;
}

</ui:copy>

## Attach language input to the Rust caret

Completion captures the owning pane, draft revision and caret. The popup
follows the caret within the mounted window. Signature help has an independent
request so waiting for one provider answer leaves the other available.
Deferred documentation follows the selected row. A new selection owns its
own request, even when it returns to a row previously selected. Rendering
and scrolling keep the current popup attached while documentation loads.

<ui:copy id="simple-browser-rust-caret-language">
type RustCompletionReading = {
  choices: CompletionItem[];
  index: number;
  documentation?: string;
  rect: NonNullable<ReturnType<RustSurface["caretRect"]>>;
  above: boolean;
  accept: (index: number, insert: boolean, punctuation?: string) => void;
};

const rustSnippetContext = new WeakMap<RustSurface, {
  session: SnippetSession | null; history: ReturnType<typeof createSourceSnippetHistory>;
}>();

function RustCaretLanguage({ buffer, pane }: { buffer: Buffer; pane: RustPane }) {
  const { client, ready, uri } = useSimpleLanguage(buffer);
  const [reading, setReading] = useState<RustCompletionReading>();
  const [hint, setHint] = useState<{ label: string; active?: [number, number] }>();
  const listID = useId();
  const path = buffer.file.path, namespace = buffer.namespace;
  useLayoutEffect(() => {
    if (!client || !ready || !sameDocumentUri(uri, documentUri(path))) return;
    const provider = client;
    const { surface } = pane;
    const { input, viewport } = surface;
    const writable = () => !buffer.readonly && !buffer.saving && !buffer.resourceDeleted && !buffer.transient && !buffer.liveRoom;
    const caretAt = () => {
      if (currentRustSource(buffer) !== pane || buffer.file.path !== path || buffer.namespace !== namespace ||
        input.ownerDocument.activeElement !== input || surface.isComposing() || surface.groupActive() ||
        buffer.resourceDeleted || buffer.transient) return;
      const { start, end } = surface.selection();
      if (start === end) return start;
    };
    let ticket = 0;
    let timer: ReturnType<typeof setTimeout> | undefined;
    let current: (() => boolean) | undefined;
    let resolving = false;
    let options: RustCompletionReading | undefined;
    let documentationTicket = 0;
    let pending: { at: number; text: string; valid: () => boolean } | undefined;
    let fields = rustSnippetContext.get(surface);
    if (!fields) {
      fields = { session: null, history: createSourceSnippetHistory(8 * 1024 * 1024, 512) };
      rustSnippetContext.set(surface, fields);
    }
    const context = fields;
    const { history } = context;
    let hintTimer: ReturnType<typeof setTimeout> | undefined;
    let hintRevision = -1, hintCaret: number | undefined, hintTicket = 0;

    function refreshHint(explicit = false) {
      const caret = caretAt();
      const revision = buffer.sourceRevision;
      if (!explicit && caret === hintCaret && revision === hintRevision) return;
      hintCaret = caret;
      hintRevision = revision;
      clearTimeout(hintTimer);
      setHint(undefined);
      const proof = ++hintTicket;
      if (caret === undefined) return;
      const valid = () => proof === hintTicket && caretAt() === caret && buffer.sourceRevision === revision;
      hintTimer = setTimeout(async () => {
        const position = surface.position();
        if (!position || !valid()) return;
        const help = await provider.signatureHelp(uri, position).catch(() => null);
        if (!help || !valid()) return;
        const label = signatureLabel(help);
        if (label) setHint({ label, active: activeParameter(help) });
      }, explicit ? 0 : 95);
    }

    function hide() {
      documentationTicket++;
      options = undefined;
      setReading(undefined);
    }
    function dismiss() {
      ticket++;
      clearTimeout(timer);
      current = undefined;
      pending = undefined;
      hide();
      if (resolving) buffer.setCompletionNotice("");
      resolving = false;
    }
    function publish() {
      if (!options || !current?.()) return;
      const caret = caretAt();
      const rect = caret === undefined ? undefined : surface.caretRect(caret);
      if (!rect) { hide(); return; }
      options = { ...options, rect, above: rect.y + rect.height + 190 > viewport.clientHeight && rect.y > 190 };
      setReading(options);
    }

    function readSelectedDocumentation() {
      if (!options) return;
      options = { ...options, documentation: undefined };
      const proof = ++documentationTicket;
      const offer = options.choices[options.index];
      void resolveCompletionDocumentation(provider, uri, offer).then(documentation => {
        if (documentation && proof === documentationTicket && options && current?.()) {
          options = { ...options, documentation };
          publish();
        }
      });
    }

</ui:copy>

### Retain linked fields across input and history

The native host offers settled input while the Rust snapshot still contains
the old text. Compute every mirror against that revision before applying the
edit. Store the session behind bounded history tokens and restore it only
against the source that owns it.

<ui:copy id="simple-browser-rust-link-fields">
    function replayContext(next: SnippetSession | null) {
      if (!context.session && !next) return;
      const capture = (session: SnippetSession | null) => session && history.hold({
        source: session.source, session, selection: EditorSelection.single(0),
      });
      const before = capture(context.session), after = capture(next);
      return (backward: boolean) => {
        const token = backward ? before : after;
        const retained = token ? history.read(token)?.session : undefined;
        context.session = retained?.source === buffer.text ? retained : null;
      };
    }

    surface.setSourceInput(({ at, removed, inserted }, nativeSelection) => {
      const source = buffer.text;
      const end = at + removed.length;
      const snippet = context.session;
      if (!snippet || snippet.source !== source || !writable() || currentRustSource(buffer) !== pane ||
        !snippet.fields.some(field => field.index === snippet?.active && !field.transform && at >= field.from && end <= field.to)) return;
      const input = editSnippet(snippet, source, at, end, inserted);
      if (!input) return false;
      const prepared = prepareEditorChanges(source, input.edits.map(edit => ({ from: edit.from, to: edit.to, insert: edit.text })));
      if ("reason" in prepared || prepared.expected !== input.session.source) return false;
      const carry = (offset: number) => input.selection.from + offset - at - inserted.length;
      if (nativeSelection.start < at || nativeSelection.end > at + inserted.length) return false;
      return {
        changes: input.edits.map(edit => ({ at: edit.from, removed: source.slice(edit.from, edit.to), inserted: edit.text })),
        selection: { start: carry(nativeSelection.start), end: carry(nativeSelection.end) },
        onReplay: replayContext(input.session),
        applied: () => { context.session = input.session; },
      };
    });

</ui:copy>

### Resolve a provider choice into one draft

Use the original retained offer for resolution. Validate its primary
replacement around the captured caret and verify the planner’s predicted
source before committing imports, replacement and final selection together.
The provider order remains intact when the typed prefix narrows the list.

<ui:copy id="simple-browser-rust-provider-offers">
    async function accept(item: CompletionItem, source: string, from: number, caret: number,
                          valid: () => boolean, insert: boolean, punctuation?: string) {
      hide();
      if (!writable()) {
        buffer.setCompletionNotice(buffer.liveRoom ? "Completion edits require a private draft." : "Completion source is read-only or saving.");
        return;
      }
      resolving = true;
      if (punctuation) pending = { at: caret, text: punctuation, valid };
      buffer.setCompletionNotice("Resolving completion…");
      try {
        const resolved = await resolveSnippetCompletion(item, {
          source, from: caret, to: caret, current: valid,
          request: async original => await provider.request("completionItem/resolve", { ...original, textDocument: { uri } }) as CompletionItem,
        });
        if (!valid()) return;
        if (!writable()) throw Error("Completion source is no longer writable.");
        const draft = planCompletion(uri, resolved, { text: source, writable: writable() }, from, caret,
          completionExpansion(resolved), insert, punctuation);
        if (draft.path !== path || !draft.primary || draft.primary.from > caret || draft.primary.to < caret) {
          throw Error("Completion no longer matches the caret.");
        }
        const patch = draft.plan.patches[0];
        const snippet = context.session;
        const inner = draft.fields.map(field => ({ ...field, from: field.from - draft.insertionFrom, to: field.to - draft.insertionFrom }));
        const linked = snippet ? (inner.length ? nestSnippet(snippet, source, draft.primary, draft.additional ?? [], inner) :
          completeSnippet(snippet, source, draft.primary, draft.additional ?? [])) : undefined;
        if (snippet && !linked) throw Error("The completion would cross linked fields. Finish the template first.");
        const expected = linked?.session.source ?? patch?.after ?? source;
        const next = linked?.session ?? beginSnippet(expected, draft.fields);
        if (!next && draft.fields.some(field => field.index > 0)) throw Error("The template fields could not be prepared.");
        const changes = (linked?.edits ?? patch?.edits ?? []).map(edit => ({ from: edit.from, to: edit.to, insert: edit.text }));
        const prepared = prepareEditorChanges(source, changes);
        if ("reason" in prepared) throw Error(prepared.reason);
        if (!valid()) return;
        if (prepared.expected !== expected) throw Error("The completion plan does not match its draft.");
        const target = linked?.selection ?? draft.selection;
        const selection = { start: target.from, end: target.to };
        const applied = !changes.length ? surface.selectRange(selection) : surface.replaceMatches(changes.map(edit => ({
          at: edit.from, removed: source.slice(edit.from, edit.to), inserted: edit.insert,
        })), selection, replayContext(next));
        if (!applied) throw Error("The complete draft could not be applied. Request completions again.");
        context.session = next;
        resolving = false;
        pending = undefined;
        buffer.setCompletionNotice(changes.length ? "Completion applied · draft" : "Completion selected");
        if (punctuation) query(false, punctuation);
      } catch (error) {
        if (valid()) {
          resolving = false;
          pending = undefined;
          if (punctuation) surface.replaceMatch({ start: caret, end: caret }, "", punctuation, false);
          buffer.setCompletionNotice(error instanceof Error ? error.message : String(error));
        }
      }
    }
    function query(explicit: boolean, typed?: string) {
      dismiss();
      const caret = caretAt();
      if (caret === undefined || beforeSplitScalar(buffer.text, caret) !== caret) return false;
      const proof = ticket, source = buffer.text, revision = buffer.sourceRevision;
      const word = sourceIdentifierPrefix(source, caret);
      const trigger = explicit ? undefined : providerCompletionTrigger(provider, typed);
      if (!word || (!word.text && !trigger && !explicit)) return false;
      const valid = () => proof === ticket && caretAt() === caret && buffer.sourceRevision === revision;
      current = valid;
      timer = setTimeout(async () => {
        const position = surface.position();
        if (!position || !valid()) return;
        const context = trigger ? { triggerKind: 2 as const, triggerCharacter: trigger } : { triggerKind: 1 as const };
        const request = () => provider.completion(uri, position, context, supportedSnippetTransformPrograms);
        let obsolete = false;
        let supplied = await request().catch(error => {
          obsolete = error instanceof Error && error.message.includes("Source or ownership changed");
          return [];
        });
        if (!valid()) return;
        if (!supplied.length && (obsolete || trigger || explicit)) {
          await new Promise(resolve => setTimeout(resolve, 180));
          if (!valid()) return;
          supplied = await request().catch(() => []);
        }
        if (!valid()) return;
        const choices = supplied.filter(item => typeof item?.label === "string" &&
          providerCompletionMatches(item, word.text, position)).slice(0, 160);
        const rect = surface.caretRect(caret);
        if (!choices.length || !rect) { current = undefined; return; }
        options = { choices, index: 0, rect, above: false, accept: (index, insert, punctuation) => {
          if (valid() && choices[index]) void accept(choices[index], source, word.from, caret, valid, insert, punctuation);
        } };
        readSelectedDocumentation();
        publish();
      }, explicit ? 0 : 75);
      return true;
    }

</ui:copy>

### Route native input and keep the popup out of the layout

Keyboard and pointer choices share acceptance. A following typed character
cancels a held punctuation commit and keeps the two literal characters in
order. A detached pane, obsolete selection or changed draft retires its
pending replies.

<ui:copy id="simple-browser-rust-completion-input">
    function key(event: KeyboardEvent) {
      if (event.isComposing || surface.isComposing()) return;
      if (event.ctrlKey && !event.altKey && !event.metaKey && event.code === "Space") {
        if (event.shiftKey && caretAt() !== undefined) refreshHint(true);
        else if (!query(true)) return;
        event.preventDefault(); event.stopImmediatePropagation(); return;
      }
      if (event.key === "Escape" && current) {
        const literal = pending;
        if (literal?.valid()) surface.replaceMatch({ start: literal.at, end: literal.at }, "", literal.text, false);
        dismiss(); event.preventDefault(); event.stopImmediatePropagation(); return;
      }
      const snippet = context.session;
      if (snippet && event.key === "Escape") {
        context.session = null; event.preventDefault(); event.stopImmediatePropagation(); return;
      }
      if (snippet && event.key === "Tab" && !event.altKey && !event.ctrlKey && !event.metaKey && (event.shiftKey || !options)) {
        const { start, end } = surface.selection();
        const step = advanceSnippet(snippet, buffer.text, start, end, event.shiftKey ? -1 : 1);
        if (step && surface.selectRange({ start: step.selection.from, end: step.selection.to })) {
          context.session = step.session;
          dismiss(); event.preventDefault(); event.stopImmediatePropagation(); return;
        }
      }
      if (!options || !current?.() || event.altKey || event.ctrlKey || event.metaKey || event.shiftKey) return;
      const { index, choices, accept } = options;
      if (event.key === "ArrowDown" || event.key === "ArrowUp") {
        const next = (index + choices.length + (event.key === "ArrowDown" ? 1 : -1)) % choices.length;
        options = { ...options, index: next };
        readSelectedDocumentation();
        publish();
      } else if (event.key === "Tab" || event.key === "Enter") {
        accept(index, event.key === "Enter");
      } else return;
      event.preventDefault(); event.stopImmediatePropagation();
    }
    function typed(event: Event) {
      const edit = event as InputEvent;
      if (edit.isComposing || surface.isComposing()) return;
      if (edit.inputType === "insertText" || edit.inputType === "deleteContentBackward") query(false, edit.data ?? undefined);
      else dismiss();
    }
    function beforeInput(event: InputEvent) {
      if (!event.cancelable || event.isComposing || event.inputType !== "insertText" || !event.data) return;
      const literal = pending;
      if (literal?.valid()) {
        const text = literal.text + event.data;
        if ("reason" in prepareEditorChanges(buffer.text, [{ from: literal.at, to: literal.at, insert: text }])) return;
        if (!surface.replaceMatch({ start: literal.at, end: literal.at }, "", text, false)) return;
        event.preventDefault(); event.stopImmediatePropagation();
        query(false, event.data);
        return;
      }
      if (!options || !current?.() || !writable() || !/^[\p{P}\p{S}]$/u.test(event.data)) return;
      const { choices, index, accept } = options;
      const characters = choices[index].commitCharacters;
      if (!Array.isArray(characters) || !characters.includes(event.data)) return;
      event.preventDefault(); event.stopImmediatePropagation();
      accept(index, true, event.data);
    }
    const invalidate = () => {
      if (current && !current()) dismiss();
      if (context.session?.source !== buffer.text) context.session = null;
      refreshHint();
    };
    const caretEvents = ["focus", "blur", "select", "selectionchange", "keyup", "compositionstart", "compositionend"];
    const closeEvents = ["blur", "pointerdown", "compositionstart"];
    for (const event of caretEvents) input.addEventListener(event, invalidate);
    for (const event of closeEvents) input.addEventListener(event, dismiss);
    input.addEventListener("keydown", key, true);
    input.addEventListener("beforeinput", beforeInput, true);
    input.addEventListener("input", typed);
    for (const node of [viewport, input]) node.addEventListener("scroll", publish, { passive: true });
    const observer = new ResizeObserver(publish);
    observer.observe(viewport);
    const unsubscribe = buffer.subscribe(() => queueMicrotask(invalidate));
    return () => {
      dismiss();
      surface.setSourceInput();
      clearTimeout(hintTimer);
      hintTicket++;
      hintCaret = undefined;
      hintRevision = buffer.sourceRevision;
      setHint(undefined);
      unsubscribe();
      for (const event of caretEvents) input.removeEventListener(event, invalidate);
      for (const event of closeEvents) input.removeEventListener(event, dismiss);
      input.removeEventListener("keydown", key, true);
      input.removeEventListener("beforeinput", beforeInput, true);
      input.removeEventListener("input", typed);
      for (const node of [viewport, input]) node.removeEventListener("scroll", publish);
      observer.disconnect();
    };
  }, [buffer, pane, client, ready, uri, path, namespace]);
  const selected = reading ? `${listID}-${reading.index}` : undefined;
  const selectedRow = useRef<HTMLDivElement>(null);
  useLayoutEffect(() => {
    const input = pane.surface.input;
    if (!selected) return;
    input.setAttribute("aria-controls", listID);
    input.setAttribute("aria-activedescendant", selected);
    const row = selectedRow.current;
    const list = row?.parentElement;
    if (row && list) {
      if (row.offsetTop < list.scrollTop) list.scrollTop = row.offsetTop;
      else if (row.offsetTop + row.offsetHeight > list.scrollTop + list.clientHeight) {
        list.scrollTop = row.offsetTop + row.offsetHeight - list.clientHeight;
      }
    }
    return () => { input.removeAttribute("aria-controls"); input.removeAttribute("aria-activedescendant"); };
  }, [listID, pane, selected]);
  const signature = hint && <div className="cm-lsp-signature simple-rust-signature" role="status">
    {hint.active ? <>{hint.label.slice(0, hint.active[0])}<strong>{hint.label.slice(...hint.active)}</strong>{hint.label.slice(hint.active[1])}</> : hint.label}
  </div>;
  if (!reading) return signature || null;
  const { choices, index, rect, above, accept, documentation } = reading;
  const { info } = completionPresentation(choices[index], documentation);
  return <>{signature}<div className="simple-rust-completion" data-above={above}
    style={{ left: `min(${rect.x}px, max(0px, calc(100% - 340px)))`, top: above ? rect.y : rect.y + rect.height }}>
    <div role="listbox" aria-label="Completions" id={listID}>
      {choices.map((item, offset) => <div role="option" id={`${listID}-${offset}`} key={offset}
        ref={offset === index ? selectedRow : undefined} aria-selected={offset === index}
        onPointerDown={event => event.preventDefault()} onClick={() => accept(offset, true)}>
        <span className={"hick-completion-" + (LSP_KINDS[item.kind ?? 1] ?? "text")}><b aria-label={LSP_KINDS[item.kind ?? 1] ?? "symbol"}>{completionKindMark(item.kind)} </b>{completionPresentation(item).displayLabel}</span><small>{completionPresentation(item).detail}</small>
      </div>)}
    </div>
    {info && <div className="simple-rust-completion-info">{info}</div>}
  </div></>;
}

</ui:copy>

## Paint provider annotations in the existing Rust viewport

Read semantic tokens for the exact draft and inlays for the mounted rows.
Keep these reads independent. Paint only ranges that fit the native geometry.
The native selection and marked-text session take priority over projected
colour. Put hints after the existing source on their row to avoid shifting
columns or covering code. A diagnostic needs current source evidence before
it can mark a position.

Hover uses the visible row hit test or the native caret with Shift-F1 or
Edit → Language tools. The menu gives touch users the same reading without
competing with the platform's long-press selection gesture. Publish
current diagnostics as soon as the reading opens. Enrich that reading with
provider documentation only while its location is still current. Group
diagnostics by authored line for the viewport rail. The rail adds one
diagnostic action per visible row alongside the existing document actions.
When they share a row, the existing three-dot button opens their grid. A
tap on the diagnostic action opens its reading to the left of the rail and
keeps focus and selection in the editor. Keyboard activation focuses the
reading and Escape returns focus to the trigger. Asking for a fix hands
the original diagnostic and range to workspace review.

<ui:copy id="simple-browser-rust-inline-language">
const inspectRustCaret = new WeakMap<Buffer, () => boolean>();

type RustGutterReading = {
  trigger: HTMLButtonElement;
  action: RustDiagnosticAction;
  focus: boolean;
};

type RustHoverReading = {
  rect: NonNullable<ReturnType<RustSurface["caretRect"]>>;
  maxHeight: number;
  above: boolean;
  text: string;
  gutter?: RustGutterReading;
  problems: LspDiagnostic[];
  review?: (diagnostic: LspDiagnostic) => void;
};

function RustHover({ buffer, pane }: { buffer: Buffer; pane: RustPane }) {
  const { client, ready, uri, diagnostics, diagnosticSource } = useSimpleLanguage(buffer);
  const { text, sourceRevision, namespace } = buffer;
  const path = buffer.file.path;
  const latest = useRef({ diagnostics, diagnosticSource });
  latest.current = { diagnostics, diagnosticSource };
  const byLine = useMemo(() => {
    const rows = new Map<number, LspDiagnostic[]>();
    for (const diagnostic of diagnostics.slice(0, 4096)) {
      if ((diagnosticBoundSource(diagnostic) ?? diagnosticSource) !== text) continue;
      const line = diagnostic.range.start.line;
      const found = rows.get(line);
      if (found) found.push(diagnostic);
      else rows.set(line, [diagnostic]);
    }
    return rows;
  }, [diagnostics, diagnosticSource, text]);
  const panel = useRef<HTMLDivElement>(null);
  const openGutter = useRef<OpenRustDiagnostics>(() => {});
  const dismiss = useRef<() => void>(() => {});
  const [reading, setReading] = useState<RustHoverReading>();
  const focusGutterReading = reading?.gutter?.focus ? reading.gutter.trigger : undefined;
  useLayoutEffect(() => {
    if (focusGutterReading) panel.current?.focus({ preventScroll: true });
  }, [focusGutterReading]);

  useLayoutEffect(() => {
    if (!client || !ready || !sameDocumentUri(uri, documentUri(path))) return;
    const provider = client;
    const { surface } = pane;
    const { input, viewport } = surface;
    let timer: ReturnType<typeof setTimeout> | undefined;
    let retired = false, ticket = 0;
    let offset: number | undefined;
    let keyboard = false;
    let gutterTrigger: HTMLButtonElement | undefined;
    let origin: ReturnType<RustSurface["selection"]> | undefined;

    function clear() {
      clearTimeout(timer);
      ticket++;
      offset = undefined;
      origin = undefined;
      keyboard = false;
      gutterTrigger = undefined;
      setReading(undefined);
    }
    dismiss.current = clear;
    const current = () => !retired && currentRustSource(buffer) === pane && !surface.isComposing() &&
      buffer.sourceRevision === sourceRevision && buffer.file.path === path && buffer.namespace === namespace &&
      !buffer.resourceDeleted;

    function show(at: number, fromKeyboard: boolean, gutter?: RustGutterReading) {
      if (!current()) return;
      clearTimeout(timer);
      offset = at;
      keyboard = fromKeyboard;
      gutterTrigger = gutter?.trigger;
      const selection = surface.selection();
      origin = selection;
      const request = ++ticket;
      const interaction = surface.interaction;
      const valid = () => request === ticket && current() && selectionCurrent(selection) && surface.interaction === interaction;
      timer = setTimeout(async () => {
        if (!valid()) return;
        const position = surface.positionAt(at);
        const anchor = gutter?.trigger.getBoundingClientRect();
        const bounds = anchor && viewport.getBoundingClientRect();
        const rect = anchor && bounds ? { x: anchor.left - bounds.left, y: anchor.top - bounds.top,
          width: anchor.width, height: anchor.height } : surface.caretRect(at);
        if (!position || !rect || gutter && !gutter.trigger.isConnected) { clear(); return; }
        const reported = latest.current;
        const problems = gutter ? gutter.action.diagnostics.filter(diagnostic => reported.diagnostics.includes(diagnostic)) : reported.diagnostics.filter(diagnostic => {
          if ((diagnosticBoundSource(diagnostic) ?? reported.diagnosticSource) !== text) return false;
          const start = surface.offsetAt(diagnostic.range.start), end = surface.offsetAt(diagnostic.range.end);
          return start !== undefined && end !== undefined && start <= at && (at < end || at === start && start === end);
        }).slice(0, 8);
        const below = viewport.clientHeight - rect.y - (gutter ? 0 : rect.height);
        const aboveSpace = rect.y + (gutter ? rect.height : 0);
        const above = below < 180 && aboveSpace > below;
        const review = !buffer.readonly && !buffer.liveRoom && provider.serverCapabilities?.codeActionProvider
          ? (diagnostic: LspDiagnostic) => {
            if (!current() || !selectionCurrent(selection) || surface.interaction !== interaction || buffer.readonly || buffer.liveRoom) return;
            requestContextualAction({
              buffer, diagnostic, range: diagnostic.range,
              current: () => current() && selectionCurrent(selection) && surface.interaction === interaction,
            });
            clear();
          } : undefined;
        const base = { rect, above, gutter, maxHeight: Math.min(240, Math.max(0, above ? aboveSpace : below)), problems, review };
        if (gutter && !problems.length) { clear(); return; }
        setReading(problems.length ? { ...base, text: "" } : undefined);
        if (gutter || !provider.serverCapabilities?.hoverProvider) return;
        const answer = await provider.hover(uri, position).catch(() => null);
        if (!valid()) return;
        const documentation = hoverText(answer?.contents).trim().slice(0, 16000);
        if (documentation) setReading({ ...base, text: documentation });
      }, gutter || fromKeyboard ? 0 : 280);
    }
    openGutter.current = (trigger, action, focus) => {
      if (gutterTrigger === trigger) clear();
      else show(action.from, false, { trigger, action, focus });
    };
    function outside(event: PointerEvent) {
      if (!gutterTrigger || !(event.target instanceof Node) ||
        gutterTrigger.contains(event.target) || panel.current?.contains(event.target)) return;
      clear();
    }
    function move(event: PointerEvent) {
      if (gutterTrigger || event.pointerType !== "mouse" || event.buttons || !current()) return;
      const at = surface.sourceOffsetAtPoint(event.clientX, event.clientY);
      if (at === undefined) clear();
      else if (at !== offset) show(at, false);
    }
    function leave(event: PointerEvent | FocusEvent) {
      if (gutterTrigger && event.type === "pointerleave") return;
      if (event.relatedTarget instanceof Node && panel.current?.contains(event.relatedTarget)) return;
      clear();
    }
    function selectionCurrent(expected: ReturnType<RustSurface["selection"]>) {
      const selected = surface.selection();
      return expected.start === selected.start && expected.end === selected.end && expected.direction === selected.direction;
    }
    function selectionChanged() {
      if (origin && !selectionCurrent(origin)) clear();
    }
    function focusAction(event: KeyboardEvent) {
      if (!keyboard || event.key !== "Tab" || event.shiftKey || event.altKey || event.ctrlKey || event.metaKey) return;
      const action = panel.current?.querySelector("button");
      if (!action) return;
      event.preventDefault();
      event.stopImmediatePropagation();
      action.focus();
    }
    function inspectCaret() {
      if (!current()) return false;
      const position = surface.position();
      const at = position && surface.offsetAt(position);
      if (at === undefined) return false;
      input.focus({ preventScroll: true });
      show(at, true);
      return true;
    }
    inspectRustCaret.set(buffer, inspectCaret);
    function key(event: KeyboardEvent) {
      if (event.key === "F1" && event.shiftKey && !event.altKey && !event.ctrlKey && !event.metaKey && inspectCaret()) {
        event.preventDefault();
      } else if (event.key !== "Tab") clear();
    }
    const invalidators = ["input", "compositionstart", "pointerdown"];
    for (const event of invalidators) input.addEventListener(event, clear);
    viewport.addEventListener("pointermove", move);
    viewport.addEventListener("pointerleave", leave);
    viewport.addEventListener("scroll", clear);
    input.addEventListener("blur", leave);
    input.addEventListener("select", selectionChanged);
    input.addEventListener("selectionchange", selectionChanged);
    input.addEventListener("keydown", focusAction, true);
    input.addEventListener("keydown", key);
    input.ownerDocument.addEventListener("pointerdown", outside, true);
    const observer = new ResizeObserver(clear);
    observer.observe(viewport);
    return () => {
      retired = true;
      clear();
      openGutter.current = () => {};
      if (inspectRustCaret.get(buffer) === inspectCaret) inspectRustCaret.delete(buffer);
      input.ownerDocument.removeEventListener("pointerdown", outside, true);
      observer.disconnect();
      for (const event of invalidators) input.removeEventListener(event, clear);
      viewport.removeEventListener("pointermove", move);
      viewport.removeEventListener("pointerleave", leave);
      viewport.removeEventListener("scroll", clear);
      input.removeEventListener("blur", leave);
      input.removeEventListener("select", selectionChanged);
      input.removeEventListener("selectionchange", selectionChanged);
      input.removeEventListener("keydown", focusAction, true);
      input.removeEventListener("keydown", key);
    };
  }, [buffer, pane, client, ready, uri, text, sourceRevision, namespace, path]);

  const comparison = useGitComparison(buffer, {
    focus: () => pane.surface.input.focus({preventScroll: true}),
    replace: (before, {from, to, insert}) => currentRustSource(buffer) === pane && !pane.surface.isComposing() &&
      pane.surface.replaceMatches([{at: from, removed: before.slice(from, to), inserted: insert}]),
  });
  const comparisons = useMemo(() => new Map(comparison.actions.map(action => [action.line, action])), [comparison.actions]);
  const rail = <RustRichRail buffer={buffer} surface={pane.surface} diagnostics={byLine} comparisons={comparisons}
    activeComparisonLine={comparison.activeLine} openDiagnostics={(trigger, action, focus) => openGutter.current(trigger, action, focus)}
    openDiagnosticOffset={reading?.gutter?.action.from} />;
  return <>{rail}{comparison.panel}{reading && <RustHoverPanel reading={reading} panel={panel} dismiss={dismiss.current} buffer={buffer} pane={pane} />}</>;
}

function RustHoverPanel({ reading, panel, dismiss, buffer, pane }: {
  reading: RustHoverReading; panel: React.RefObject<HTMLDivElement>; dismiss: () => void; buffer: Buffer; pane: RustPane;
}) {
  const { rect, maxHeight, above, problems, review, gutter } = reading;
  return <div className="cm-lsp-hover simple-rust-hover" ref={panel}
    aria-label="Source information" role="region" data-above={above} tabIndex={gutter ? -1 : undefined}
    style={gutter
      ? { right: `calc(100% - ${rect.x - 4}px)`, top: above ? rect.y + rect.height : rect.y,
        maxWidth: Math.min(340, Math.max(0, rect.x - 4)), maxHeight }
      : { left: `min(${rect.x}px, max(0px, calc(100% - 340px)))`, top: above ? rect.y : rect.y + rect.height, maxHeight }}
    onPointerLeave={event => {
      if (!gutter && !panel.current?.contains(document.activeElement) && event.relatedTarget !== pane.surface.input) dismiss();
    }}
    onBlur={event => { if (!event.currentTarget.contains(event.relatedTarget)) dismiss(); }}
    onKeyDown={event => {
      if (event.key !== "Escape") return;
      event.stopPropagation();
      dismiss();
      if (gutter?.focus && gutter.trigger.isConnected) gutter.trigger.focus({ preventScroll: true });
      else focusSourceEditor(buffer);
    }}>
    {problems.map((diagnostic, index) => <div key={index}>
      <span className={diagnostic.severity === 1 ? "cm-lsp-hover-error" : diagnostic.severity === 2 ? "cm-lsp-hover-warn" : "cm-lsp-hover-note"}>
        {diagnostic.message}{diagnostic.source ? ` (${diagnostic.source})` : ""}
      </span>
      {review && <button onPointerDown={event => event.preventDefault()} onClick={() => review(diagnostic)}>Review quick fixes</button>}
    </div>)}
    {reading.text && <div ref={node => { if (node) node.replaceChildren(renderHoverMarkdown(reading.text)); }} />}
  </div>;
}

function RustInlineLanguage({ buffer, pane }: { buffer: Buffer; pane: RustPane }) {
  const session = useSimpleLanguage(buffer);
  const { client, ready, uri, diagnostics, diagnosticSource } = session;
  const { text, sourceRevision, namespace, resourceDeleted } = buffer;
  const path = buffer.file.path;
  const rail = useRef<HTMLDivElement>(null);
  const diagnosticsRef = useRef({ diagnostics, diagnosticSource });
  diagnosticsRef.current = { diagnostics, diagnosticSource };
  const redraw = useRef<() => void>(() => {});
  useLayoutEffect(() => {
    const layer = rail.current;
    if (!client || !ready || !layer || resourceDeleted || !sameDocumentUri(uri, documentUri(path))) return;
    const provider = client, overlay = layer;
    const { surface } = pane;
    const { viewport, input } = surface;
    const window = input.ownerDocument.defaultView;
    if (!window) return;
    let retired = false, frame = 0, tokenTicket = 0, hintTicket = 0;
    let semantic = new Map<number, SemanticToken[]>();
    let hints = new Map<number, InlayHint[]>();
    let hintViewport = "";
    let semanticTimer: ReturnType<typeof setTimeout> | undefined;
    let hintTimer: ReturnType<typeof setTimeout> | undefined;
    const current = () => !retired && currentRustSource(buffer) === pane && buffer.sourceRevision === sourceRevision &&
      buffer.file.path === path && buffer.namespace === namespace && !buffer.resourceDeleted;
    const document = input.ownerDocument;
    const spanAt = (range: LspRange) => {
      if (!range?.start || !range.end) return;
      const start = surface.offsetAt(range.start), end = surface.offsetAt(range.end);
      if (start === undefined || end === undefined || start >= end ||
        beforeSplitScalar(text, start) !== start || beforeSplitScalar(text, end) !== end) return;
      return { start, end };
    };
    function addRow<T>(map: Map<number, T[]>, line: number, item: T) {
      const row = map.get(line);
      if (row) row.push(item);
      else map.set(line, [item]);
    }
    function tokenRead() {
      clearTimeout(semanticTimer);
      const ticket = ++tokenTicket;
      const legend = semanticLegend(provider);
      if (!legend) return;
      semanticTimer = setTimeout(async () => {
        if (!current()) return;
        const data = await provider.semanticTokens(uri).catch(() => null);
        if (!current() || ticket !== tokenTicket || !data || data.length % 5 !== 0 || data.length > 1_000_000 ||
          !data.every(value => Number.isInteger(value) && value >= 0 && value <= 0xffffffff)) return;
        const rows = new Map<number, SemanticToken[]>();
        for (const token of decodeSemanticTokens(data, legend)) addRow(rows, token.line, token);
        semantic = rows;
        schedule();
      }, 130);
    }
    function hintRead(first: number, last: number) {
      const key = first + ":" + last;
      if (!provider.serverCapabilities?.inlayHintProvider || key === hintViewport) return;
      hintViewport = key;
      clearTimeout(hintTimer);
      const ticket = ++hintTicket;
      hintTimer = setTimeout(async () => {
        if (!current()) return;
        const answer = await provider.inlayHints(uri, {
          start: { line: first, character: 0 }, end: { line: last, character: surface.lineLength(last) },
        }).catch(() => null);
        if (!current() || ticket !== hintTicket) return;
        if (!answer) { hintViewport = ""; return; }
        const rows = new Map<number, InlayHint[]>();
        for (const hint of answer.slice(0, 1024)) {
          const position = hint?.position;
          if (!position || position.line < first || position.line > last || surface.offsetAt(position) === undefined ||
            !(typeof hint.label === "string" || Array.isArray(hint.label) && hint.label.every(part => typeof part?.value === "string"))) continue;
          addRow(rows, position.line, hint);
        }
        hints = rows;
        schedule();
      }, 100);
    }
    function locate(element: HTMLElement, rect: { x: number; y: number; width: number; height: number }) {
      Object.assign(element.style, { left: `${rect.x}px`, top: `${rect.y}px`, width: `${rect.width}px`, height: `${rect.height}px` });
    }
    function paint() {
      frame = 0;
      const children: HTMLElement[] = [];
      const rows = current() && !surface.isComposing() ? surface.visibleRows() : [];
      const visible = rows.length ? surface.visiblePreviewOffsets() : undefined;
      if (visible) {
        hintRead(rows[0].line, rows[rows.length - 1].line);
        const bounded = ({ start, end }: Span) => start >= visible.start && end <= visible.end;
        for (const row of rows) {
          for (const token of semantic.get(row.line) ?? []) {
            if (token.type === "variable" && !token.modifiers.includes("defaultLibrary")) continue;
            const range = spanAt(tokenRange(token));
            if (!range || !bounded(range)) continue;
            const rect = surface.inlineRect(range);
            if (!rect) continue;
            const mark = document.createElement("span");
            mark.className = "simple-rust-semantic";
            mark.dataset.type = token.type;
            if (token.modifiers.includes("defaultLibrary")) mark.dataset.standardLibrary = "true";
            mark.dataset.start = String(range.start);
            mark.setAttribute("aria-hidden", "true");
            mark.textContent = text.slice(range.start, range.end);
            locate(mark, rect);
            children.push(mark);
          }
          const labels = (hints.get(row.line) ?? []).filter(hint => {
            const offset = surface.offsetAt(hint.position);
            return offset !== undefined && offset >= visible.start && offset <= visible.end && beforeSplitScalar(text, offset) === offset;
          }).map(hint => inlayText(hint).trim()).filter(Boolean);
          if (!labels.length) continue;
          const end = surface.offsetAt({ line: row.line, character: surface.lineLength(row.line) });
          const rect = end === undefined ? undefined : surface.caretRect(end);
          if (!rect || rect.x + 30 >= viewport.clientWidth) continue;
          const hint = document.createElement("span");
          hint.className = "simple-rust-inlay";
          hint.dataset.line = String(row.line);
          const label = labels.join("  ·  ");
          hint.textContent = label.slice(0, beforeSplitScalar(label, Math.min(320, label.length)));
          locate(hint, { ...rect, x: rect.x + 8, width: viewport.clientWidth - rect.x - 12 });
          children.push(hint);
        }
        const reported = diagnosticsRef.current;
        for (const diagnostic of reported.diagnostics.slice(0, 4096)) {
          if ((diagnosticBoundSource(diagnostic) ?? reported.diagnosticSource) !== text) continue;
          const range = spanAt(diagnostic.range);
          if (!range || !bounded(range)) continue;
          const rect = surface.occurrenceRect(range);
          if (!rect) continue;
          const mark = document.createElement("span");
          mark.className = "simple-rust-diagnostic";
          mark.dataset.severity = String(diagnostic.severity ?? 1);
          mark.dataset.start = String(range.start);
          mark.setAttribute("aria-hidden", "true");
          locate(mark, rect);
          children.push(mark);
        }
      }
      overlay.replaceChildren(...children);
    }
    function schedule() { if (!frame) frame = window!.requestAnimationFrame(paint); }
    redraw.current = schedule;
    const unsubscribe = provider.onServerCapabilities(() => { hintViewport = ""; tokenRead(); schedule(); });
    const observer = new ResizeObserver(schedule);
    observer.observe(viewport);
    const events = ["focus", "blur", "select", "selectionchange", "input", "keyup", "pointerup", "scroll", "compositionstart", "compositionend"];
    for (const event of events) input.addEventListener(event, schedule);
    viewport.addEventListener("scroll", schedule, { passive: true });
    const stopPresence = surface.observePresence(schedule);
    tokenRead();
    schedule();
    return () => {
      retired = true;
      redraw.current = () => {};
      unsubscribe();
      stopPresence?.();
      clearTimeout(semanticTimer);
      clearTimeout(hintTimer);
      window.cancelAnimationFrame(frame);
      observer.disconnect();
      for (const event of events) input.removeEventListener(event, schedule);
      viewport.removeEventListener("scroll", schedule);
      overlay.replaceChildren();
    };
  }, [buffer, pane, client, ready, uri, path, namespace, text, sourceRevision, resourceDeleted]);
  useLayoutEffect(() => redraw.current(), [diagnostics, diagnosticSource]);
  return <div className="simple-rust-inline-language" ref={rail} />;
}

</ui:copy>

## Match delimiters using the source grammar

The textarea measures the matching marks. CodeMirror’s syntax matcher runs
on a separate parse-only state created when the caret gets next to a bracket.
Skip matches inside a comment or string and leave the editor interactive
when the parser cannot finish within the available work budget.

<ui:copy id="simple-browser-rust-delimiters">
function RustDelimiters({ buffer, pane }: { buffer: Buffer; pane: RustPane }) {
  const rail = useRef<HTMLDivElement>(null);
  const { text, sourceRevision, namespace } = buffer;
  const path = buffer.file.path;
  useLayoutEffect(() => {
    const layer = rail.current;
    if (!layer || !languageFromPath(path) || text.length > 200_000) return;
    const { surface } = pane, { input, viewport } = surface;
    const window = input.ownerDocument.defaultView;
    if (!window) return;
    const document = input.ownerDocument;
    const overlay = layer;
    const scan = 10_000, bracket = /[()[\]{}]/;
    let lastCaret: number | undefined;
    let match: ReturnType<typeof matchBrackets>;
    let frame = 0;
    let parseTimer: ReturnType<typeof setTimeout> | undefined;
    let attemptedCaret: number | undefined, attempts = 0;
    function paint() {
      frame = 0;
      const { start, end } = surface.selection();
      const applicable = currentRustSource(buffer) === pane && buffer.sourceRevision === sourceRevision &&
        buffer.namespace === namespace && buffer.file.path === path && input === document.activeElement &&
        !surface.isComposing() && start === end && bracket.test(text.slice(Math.max(0, end - 1), end + 1));
      if (!applicable) {
        lastCaret = undefined;
        attemptedCaret = undefined;
        match = null;
        overlay.replaceChildren();
        return;
      }
      if (lastCaret !== end) {
        if (attemptedCaret !== end) { attemptedCaret = end; attempts = 0; }
        const parsed = readEditorStructure(surface, text, path, end + scan + 1);
        if (parsed === undefined) return;
        if (!parsed) {
          overlay.replaceChildren();
          clearTimeout(parseTimer);
          if (++attempts < 5) parseTimer = setTimeout(schedule, 35);
          return;
        }
        lastCaret = end;
        match = sourceDelimiterMatch(parsed, end, text.length);
      }
      const marks: HTMLSpanElement[] = [];
      for (const range of [match?.start, match?.end]) {
        if (!range) continue;
        const rect = surface.occurrenceRect({ start: range.from, end: range.to });
        if (!rect) continue;
        const mark = document.createElement("span");
        mark.className = "simple-rust-delimiter";
        mark.dataset.match = String(match?.matched);
        mark.dataset.start = String(range.from);
        Object.assign(mark.style, { left: `${rect.x}px`, top: `${rect.y}px`, width: `${rect.width}px`, height: `${rect.height}px` });
        marks.push(mark);
      }
      overlay.replaceChildren(...marks);
    }
    function schedule() { if (!frame) frame = window!.requestAnimationFrame(paint); }
    const events = ["focus", "blur", "select", "selectionchange", "input", "keyup", "pointerup", "scroll", "compositionstart", "compositionend"];
    for (const event of events) input.addEventListener(event, schedule);
    viewport.addEventListener("scroll", schedule, { passive: true });
    const observer = new ResizeObserver(schedule);
    observer.observe(viewport);
    schedule();
    return () => {
      window.cancelAnimationFrame(frame);
      clearTimeout(parseTimer);
      observer.disconnect();
      for (const event of events) input.removeEventListener(event, schedule);
      viewport.removeEventListener("scroll", schedule);
      overlay.replaceChildren();
    };
  }, [buffer, pane, path, text, sourceRevision, namespace]);
  return <div className="simple-rust-delimiters" ref={rail} aria-hidden="true" />;
}

</ui:copy>

## Mount the language and Find controls with the existing textarea

The same body hosts both Rust panes and their overlays. Attach input
planning on the native field. The completion and template handlers run
during capture so they get the first chance at Tab or Enter, including
when the provider attaches after the editor opens. The native field still owns beforeinput,
clipboard and composition. After a literal native edit, a planner may
supply one replacement and the resulting selection. A carried pair
belongs to the exact draft and its delimiters. Moving over its closer
writes no bytes and a changed source retires unproven positions.

Line indentation and commenting use the actual authored rows. Shift-Tab
removes one indentation unit. Escape followed by Tab lets focus leave
the editor. The commenting command checks every selected row against its
language before committing one batch.

The Rust input planner uses the same lexical pairing proposal as
CodeMirror. Only an actual typed opener or single backward deletion can
request a pair edit. The input adapter updates its tracked positions once
the mounted editor confirms the exact planned transaction.

Expand selection reads a bounded grammar snapshot even when the
language provider is unavailable. The Rust bracket overlay borrows the
same cached parse. When the grammar has no
larger scope, it tries a local line or the complete source. Shrink
returns through precisely the selections from that uninterrupted
expansion. A new selection, input, or composition retires those steps.

Move, duplicate and delete operate on authored line bodies and their
adjacent separators. The same single-selection planner drives both
browser editors, including mixed line endings and an unterminated final
line. Preserve anchor and focus direction when moving or duplicating a
selection. CodeMirror keeps its existing multi-selection line commands.

<ui:copy id="simple-browser-rust-document-body">
type RustInputPlanner = NonNullable<Parameters<RustSurface["setInputPlanner"]>[0]>;
type RustInputChange = Parameters<RustInputPlanner>[0];
type RustNativeSelection = Parameters<RustInputPlanner>[1];
function pairsAfterChange(pairs: SourcePair[], { at, removed, inserted }: RustInputChange) {
  const end = at + removed.length, delta = inserted.length - removed.length;
  return pairs.flatMap(pair => {
    if (pair.open >= at && pair.open < end || pair.close >= at && pair.close < end) return [];
    return [{ ...pair, open: pair.open >= end ? pair.open + delta : pair.open,
      close: pair.close >= end ? pair.close + delta : pair.close }];
  });
}

function rustInputPlanner(buffer: Buffer, pane: RustPane, unit: string): RustInputPlanner {
  let pairs: SourcePair[] = [], revision = buffer.sourceRevision, path = buffer.file.path;
  return (native, before, after, kind) => {
    const { text, file } = buffer;
    if (currentRustSource(buffer) !== pane || buffer.readonly || pane.surface.isComposing()) return;
    if (revision !== buffer.sourceRevision || file.path !== path) pairs = [];
    const { at, removed, inserted } = native;
    const point = (offset: number): RustNativeSelection => ({ start: offset, end: offset, direction: "none" });
    const prepare = (change: RustInputChange | null, selection: RustNativeSelection, add?: SourcePair, skip?: SourcePair) => {
      const expected = change ? pairsAfterChange(pairs, change) : pairs.filter(pair => pair !== skip);
      if (add) expected.push(add);
      return { change, selection, isolate: change !== native, applied: (committed: readonly RustInputChange[]) => {
        // A linked template can replace the native proposal with a different
        // batch. Retire pair positions unless that batch kept this exact edit.
        const actual = committed[0];
        const same = change ? committed.length === 1 && actual.at === change.at &&
          actual.removed === change.removed && actual.inserted === change.inserted : !committed.length;
        pairs = same ? expected.slice(-256) : [];
        revision = buffer.sourceRevision;
        path = buffer.file.path;
      } };
    };
    if (kind === "insertParagraph" || kind === "insertLineBreak") {
      const plan = smartEnter(text, at, at + removed.length, file.path, unit, enterMode());
      if (plan.text !== inserted || plan.to !== at + removed.length || plan.caret !== after.end) {
        return prepare({ at, removed: text.slice(at, plan.to), inserted: plan.text }, point(plan.caret));
      }
    }
    const exact = at === before.start && at + removed.length === before.end;
    const backward = kind === "deleteContentBackward" && !inserted && before.start === before.end &&
      removed.length === 1 && at + 1 === before.start;
    if (backward || exact && kind === "insertText" && inserted.length === 1) {
      const pair = sourcePairProposal(text, file.path, before.start, before.end, backward ? null : inserted, pairs);
      if (pair) {
        const { start, end } = pair.selection;
        const change = pair.change;
        return prepare(change && { at: change.from, removed: text.slice(change.from, change.to), inserted: change.insert },
          start === end ? point(start) : { start, end, direction: before.direction }, pair.add, pair.skip);
      }
    }
    if (pairs.length) return prepare(native, after);
  };
}

function rustSelectedLines(surface: RustSurface, selection: RustNativeSelection) {
  const first = surface.positionAt(selection.start), last = surface.positionAt(selection.end);
  if (!first || !last) return [];
  const end = last.line - Number(selection.start !== selection.end && last.character === 0);
  const lines = [];
  for (let line = first.line; line <= end; line++) {
    const start = surface.offsetAt({ line, character: 0 });
    const endOfLine = surface.offsetAt({ line, character: surface.lineLength(line) });
    if (start === undefined || endOfLine === undefined) return [];
    lines.push({ start, end: endOfLine });
  }
  return lines;
}

// Keep delimiters and Markdown prose out of a line comment batch. The local
// language rules examine every affected row before an editor changes source.
function lineCommentChanges(text: string, from: number, to: number, lines: LineMap, path: string): AuthoredEdit[] | undefined {
  const first = lines.at(from), through = lines.at(to);
  if (first === undefined || through === undefined) return;
  const last = through - Number(to > from && lines.row(through)?.start === to);
  if (last - first >= 10_000) return;
  const firstRow = lines.row(first), lastRow = lines.row(last);
  if (!firstRow || !lastRow) return;
  const marker = lineCommentMarker(text, firstRow.start, lastRow.start, path);
  if (!marker) return;
  const rows = Array.from({ length: last - first + 1 }, (_, index) => lines.row(first + index)!);
  const positions = rows.flatMap(({ start, end }) => {
    const body = text.slice(start, end), prefix = body.match(/^[ \t]*/)![0].length;
    return prefix < body.length || rows.length === 1 ? [start + prefix] : [];
  });
  const uncomment = positions.every(at => text.startsWith(marker, at));
  return positions.map(from => uncomment
    ? { from, to: from + marker.length + Number(text[from + marker.length] === " "), insert: "" }
    : { from, to: from, insert: marker + " " });
}

function editRustLineComments(buffer: Buffer, surface: RustSurface, selection: RustNativeSelection) {
  if (buffer.readonly || buffer.saving || buffer.resourceDeleted) return false;
  const { text } = buffer;
  const edits = lineCommentChanges(text, selection.start, selection.end, rustLineMap(surface), buffer.file.path);
  return !!edits?.length && surface.replaceMatches(edits.map(({ from, to, insert }) =>
    ({ at: from, removed: text.slice(from, to), inserted: insert })));
}

function editCodeMirrorLineComments(buffer: Buffer, view: EditorView) {
  const { state } = view;
  if (view.composing || state.readOnly || !state.facet(EditorView.editable) || buffer.saving || buffer.resourceDeleted) return false;
  const source = authoredSource(state), lines = authoredLineMap(source);
  const edits = new Map<number, AuthoredEdit>();
  for (const range of state.selection.ranges) {
    const changes = lineCommentChanges(source, authoredOffset(state, range.from), authoredOffset(state, range.to), lines, buffer.file.path);
    if (!changes) return false;
    for (const change of changes) {
      const existing = edits.get(change.from);
      if (existing && (existing.to !== change.to || existing.insert !== change.insert)) return false;
      edits.set(change.from, change);
    }
  }
  if (!edits.size) return false;
  const update = authoredChanges(state, [...edits.values()].sort((left, right) => left.from - right.from));
  view.dispatch({ ...update, selection: state.selection.map(state.changes(update.changes), -1), scrollIntoView: true,
    annotations: isolateHistory.of("full"), userEvent: "input.comment" });
  return true;
}

function editRustIndent(source: string, surface: RustSurface, selection: RustNativeSelection, unit: string, backward: boolean) {
  if (!backward && selection.start === selection.end) {
    const position = surface.positionAt(selection.start);
    if (!position) return false;
    const inserted = unit === "\t" ? unit : " ".repeat(unit.length - position.character % unit.length);
    const caret = selection.start + inserted.length;
    return surface.replaceMatches([{ at: selection.start, removed: "", inserted }], { start: caret, end: caret });
  }
  const changes = rustSelectedLines(surface, selection).flatMap(({ start, end }) => {
    if (!backward) return [{ at: start, removed: "", inserted: unit }];
    const removed = source.slice(start, Math.min(end, start + unit.length)).match(/^\t|^ +/)?.[0];
    return removed ? [{ at: start, removed, inserted: "" }] : [];
  });
  return !changes.length || surface.replaceMatches(changes);
}

const lineCommands = {
  moveLinesUp: moveLineUp, moveLinesDown: moveLineDown, duplicateLines: copyLineDown, deleteLines: deleteLine,
};
type LineCommand = keyof typeof lineCommands;
type SelectionCommand = "expandSelection" | "shrinkSelection";
type EverydayCommand = LineCommand | SelectionCommand;
type MultiSelectionCommand = "rectangle" | "cursorBelow" | "cursorAbove";
type DesktopSourceCommand = EverydayCommand | MultiSelectionCommand | "toggleLineComment";
type LineMap = { at: (offset: number) => number | undefined; row: (index: number) => Span | undefined };

function isLineCommand(command: string): command is LineCommand {
  return Object.hasOwn(lineCommands, command);
}

function isSelectionCommand(command: string): command is SelectionCommand {
  return command === "expandSelection" || command === "shrinkSelection";
}

function isMultiSelectionCommand(command: string): command is MultiSelectionCommand {
  return command === "rectangle" || command === "cursorBelow" || command === "cursorAbove";
}

function validEditorOffset(source: string, at: number) {
  return Number.isSafeInteger(at) && at >= 0 && at <= source.length && beforeSplitScalar(source, at) === at &&
    !(source[at - 1] === "\r" && source[at] === "\n");
}

type SyntaxSelection = { from: number; to: number };

function syntaxGrowth(source: string, start: number, end: number, range?: SyntaxSelection | null): Span | undefined {
  if (range && validEditorOffset(source, range.from) && validEditorOffset(source, range.to) &&
      range.from <= start && range.to >= end && (range.from < start || range.to > end))
    return { start: range.from, end: range.to };
}

async function readSyntaxGrowth(path: string, source: string, ranges: readonly SyntaxSelection[]) {
  const limit = 512 * 1024;
  if (ranges.length > 256 || source.length > limit || new TextEncoder().encode(source).length > limit) return;
  try {
    if (ranges.length === 1) {
      const [{ from, to }] = ranges;
      return [(await api.syntaxSelection(path, source, from, to))?.range];
    }
    const reply = await api.syntaxSelections(path, source, ranges);
    if (reply?.ranges?.length === ranges.length) return reply.ranges;
  } catch { /* Local word and line growth stays available without the engine. */ }
}

// Keep carriage returns in the coordinate space. The shared planner uses
// row bodies for rearrangement and copies each separator from the draft.
function authoredLineMap(source: string): LineMap {
  const doc = Text.of(source.split("\n"));
  return {
    at: offset => doc.lineAt(offset).number - 1,
    row: index => {
      if (index < 0 || index >= doc.lines) return;
      const line = doc.line(index + 1);
      return { start: line.from, end: line.to - Number(line.number < doc.lines && source[line.to - 1] === "\r") };
    },
  };
}

function lineCommandEdit(source: string, selection: RustNativeSelection, lines: LineMap, command: LineCommand) {
  const start = lines.at(selection.start), end = lines.at(selection.end);
  if (start === undefined || end === undefined) return;
  const first = lines.row(start), endRow = lines.row(end);
  const lastIndex = end - Number(selection.end > selection.start && selection.end === endRow?.start);
  const last = lines.row(lastIndex);
  if (!first || !last) return;
  const previous = lines.row(start - 1), next = lines.row(lastIndex + 1);
  const selected = (delta: number, ending: number): RustNativeSelection => ({
    start: selection.start + delta,
    end: selection.end <= last.end ? selection.end + delta : last.end + delta + ending,
    direction: selection.direction,
  });
  const proposal = (at: number, to: number, inserted: string, target: RustNativeSelection) =>
    ({ change: { at, removed: source.slice(at, to), inserted }, target });
  const body = source.slice(first.start, last.end);
  if (command === "deleteLines") {
    const at = next || !previous ? first.start : previous.end;
    return proposal(at, next?.start ?? last.end, "", { start: at, end: at, direction: "none" });
  }
  if (command === "duplicateLines") {
    const separator = next ? source.slice(last.end, next.start) : previous ? source.slice(previous.end, first.start) : "\n";
    const inserted = separator + body;
    return proposal(last.end, last.end, inserted, selected(inserted.length, next ? separator.length : 0));
  }
  if (command === "moveLinesUp" && previous) {
    const separator = source.slice(previous.end, first.start);
    return proposal(previous.start, last.end, body + separator + source.slice(previous.start, previous.end),
      selected(previous.start - first.start, separator.length));
  }
  if (command === "moveLinesDown" && next) {
    const separator = source.slice(last.end, next.start), peer = source.slice(next.start, next.end);
    const ending = (lines.row(lastIndex + 2)?.start ?? next.end) - next.end;
    return proposal(first.start, next.end, peer + separator + body, selected(peer.length + separator.length, ending));
  }
}

function rustLineMap(surface: RustSurface): LineMap {
  return {
    at: offset => surface.positionAt(offset)?.line,
    row: line => {
      if (line < 0 || line >= surface.lineCount()) return;
      const start = surface.offsetAt({ line, character: 0 });
      const end = surface.offsetAt({ line, character: surface.lineLength(line) });
      return start === undefined || end === undefined ? undefined : { start, end };
    },
  };
}

// A shrink step belongs to one uninterrupted expansion sequence. Navigation
// or editing outside the sequence retires it, even if the caret later returns.
class SelectionExpansion<T> {
  private previous: T[] = [];
  private current: T | undefined;

  constructor(private equal: (left: T, right: T) => boolean) {}

  observe(selection: T) {
    if (this.current !== undefined && !this.equal(this.current, selection)) this.clear();
  }

  clear() { this.previous = []; this.current = undefined; }

  move(selection: T, expand: boolean, wider: () => T | undefined, apply: (selection: T) => boolean) {
    this.observe(selection);
    const next = expand ? wider() : this.previous.pop();
    if (!next || this.equal(next, selection)) return true;
    if (expand) this.previous.push(selection);
    this.current = next;
    if (apply(next)) return true;
    this.clear();
    return false;
  }
}

const editorStructure = new WeakMap<object, { path: string; source: string; state?: EditorState }>();

function readEditorStructure(editor: object, source: string, path: string, through: number) {
  let cached = editorStructure.get(editor);
  if (cached?.source !== source || cached.path !== path) {
    const language = languageFromPath(path);
    const state = language && source.length <= 200_000 && parserForLanguage(language)
      ? EditorState.create({ doc: source, extensions: [EditorState.lineSeparator.of("\n"), ...languageExtensions(language)] })
      : undefined;
    cached = { source, path, state };
    editorStructure.set(editor, cached);
  }
  if (cached.state) {
    const tree = ensureSyntaxTree(cached.state, Math.min(source.length, through), 8);
    return tree ? { tree, state: cached.state } : null;
  }
}

function sourceDelimiterMatch(parsed: { tree: Tree; state: EditorState }, caret: number, length: number) {
  const {tree, state} = parsed;
  const candidate = matchBrackets(state, caret, -1)
    ?? (caret > 0 ? matchBrackets(state, caret - 1, 1) : null)
    ?? matchBrackets(state, caret, 1)
    ?? (caret < length ? matchBrackets(state, caret + 1, -1) : null);
  if (!candidate) return null;
  for (let node: SyntaxNode | null = tree.resolveInner(candidate.start.from, 1); node; node = node.parent) {
    if (getStyleTags(node)?.tags.some(tag => tag.set.some(base =>
      base === syntaxTags.string || base === syntaxTags.comment || base === syntaxTags.regexp))) return null;
  }
  return candidate;
}

function widerSourceRange(source: string, selection: Span, lines: LineMap, tree?: Tree): Span | undefined {
  let best: Span | undefined;
  const boundary = (offset: number) => beforeSplitScalar(source, offset) === offset &&
    !(source[offset - 1] === "\r" && source[offset] === "\n");
  const consider = (start: number, end: number) => {
    if (start > selection.start || end < selection.end || (start === selection.start && end === selection.end) ||
      !boundary(start) || !boundary(end)) return;
    if (!best || end - start < best.end - best.start) best = { start, end };
  };
  if (tree) {
    // At token edges either adjacent nonempty node can own the position.
    for (const side of [1, -1] as const) {
      for (let node = tree.resolveInner(selection.start, side); node.parent; node = node.parent) {
        if (!node.type.isError) consider(node.from, node.to);
      }
    }
    if (best) return best;
  }
  const line = lines.at(selection.start), row = line === undefined ? undefined : lines.row(line);
  if (row && selection.end <= row.end) {
    if (!tree && selection.start === selection.end) {
      const text = source.slice(row.start, row.end), at = selection.start - row.start;
      const before = text.slice(0, at).match(/[\p{ID_Continue}$]+$/u)?.[0].length ?? 0;
      const after = text.slice(at).match(/^[\p{ID_Continue}$]+/u)?.[0].length ?? 0;
      consider(selection.start - before, selection.start + after);
    }
    consider(row.start, row.end);
  }
  consider(0, source.length);
  return best;
}

const rustEditorCommands = new WeakMap<RustSurface, (command: EverydayCommand) => boolean>();
const browserExpansions = new WeakMap<EditorView, SelectionExpansion<EditorSelection>>();
const pendingBrowserExpansion = new WeakMap<EditorView, symbol>();
const sameNativeSelection = (a: RustNativeSelection, b: RustNativeSelection) =>
  a.start === b.start && a.end === b.end && (a.start === a.end || a.direction === b.direction);

function codeMirrorLineMap(doc: EditorState["doc"], offset = (value: number) => value, index = (value: number) => value): LineMap {
  return {
    at: position => doc.lineAt(index(position)).number - 1,
    row: index => {
      if (index < 0 || index >= doc.lines) return;
      const line = doc.line(index + 1);
      return { start: offset(line.from), end: offset(line.to) };
    },
  };
}

function runCodeMirrorEverydayCommand(buffer: Buffer, view: EditorView, command: EverydayCommand) {
  if (view.composing) return false;
  const { state } = view;
  if (isLineCommand(command)) {
    if (state.readOnly || !state.facet(EditorView.editable)) return false;
    if (state.selection.ranges.length > 1) return lineCommands[command](view);
    const source = authoredSource(state), range = state.selection.main;
    const raw = (position: number) => authoredOffset(state, position);
    const lines = codeMirrorLineMap(state.doc, raw, position => editorOffset(state, position));
    const edit = lineCommandEdit(source, { start: raw(range.from), end: raw(range.to),
      direction: range.anchor > range.head ? "backward" : "forward" }, lines, command);
    if (!edit) return true;
    const { change, target } = edit;
    const next = source.slice(0, change.at) + change.inserted + source.slice(change.at + change.removed.length);
    const from = editorOffsetIn(next, target.start), to = editorOffsetIn(next, target.end);
    const selection = target.direction === "backward" ? { anchor: to, head: from } : { anchor: from, head: to };
    if (next === source) { view.dispatch({ selection, scrollIntoView: true }); return true; }
    view.dispatch({ ...authoredChanges(state, [{ from: change.at, to: change.at + change.removed.length, insert: change.inserted }]),
      selection, scrollIntoView: true, annotations: isolateHistory.of("full"), userEvent: "input.line" });
    return authoredSource(view.state) === next;
  }
  let steps = browserExpansions.get(view);
  if (!steps) { steps = new SelectionExpansion((a, b) => a.eq(b)); browserExpansions.set(view, steps); }
  const apply = (selection: EditorSelection) => {
    view.dispatch({ selection, scrollIntoView: true, userEvent: "select" });
    return view.state.selection.eq(selection);
  };
  pendingBrowserExpansion.delete(view);
  if (command === "shrinkSelection") return steps.move(state.selection, false, () => undefined, apply);
  if (usesLiteratePresentation(buffer)) {
    const owner = editors.get(buffer);
    if (!owner || owner.view !== view) return false;
    const ticket = Symbol(), mount = owner.mount, interaction = owner.interaction;
    const intent = readSourceEditorIntent(state), source = authoredSource(state);
    const { sourceRevision, file, namespace } = buffer;
    const ranges = state.selection.ranges.map(range => ({ from: authoredOffset(state, range.from), to: authoredOffset(state, range.to) }));
    pendingBrowserExpansion.set(view, ticket);
    const expansion = steps;
    void readSyntaxGrowth(file.path, source, ranges).then(result => {
      if (pendingBrowserExpansion.get(view) !== ticket || editors.get(buffer) !== owner || owner.mount !== mount ||
          owner.interaction !== interaction || !view.hasFocus || view.composing || !view.dom.isConnected ||
          readSourceEditorIntent(view.state) !== intent || buffer.text !== source || buffer.sourceRevision !== sourceRevision ||
          buffer.file !== file || buffer.namespace !== namespace || buffer.resourceDeleted) return;
      const lines = authoredLineMap(source);
      expansion.move(state.selection, true, () => EditorSelection.create(ranges.map(({ from, to }, index) => {
        const widened = syntaxGrowth(source, from, to, result?.[index]) ?? widerSourceRange(source, { start: from, end: to }, lines);
        const initial = state.selection.ranges[index];
        if (!widened) return initial;
        const start = editorOffset(view.state, widened.start), end = editorOffset(view.state, widened.end);
        return initial.anchor > initial.head ? EditorSelection.range(end, start) : EditorSelection.range(start, end);
      }), state.selection.mainIndex), apply);
    });
    return true;
  }
  return steps.move(state.selection, true, () => {
    const source = state.doc.toString();
    const through = state.selection.ranges.at(-1)!.to + 10_000;
    const tree = readEditorStructure(view, source, buffer.file.path, through)?.tree;
    const lines = codeMirrorLineMap(state.doc);
    const ranges = state.selection.ranges.map(range => {
      const wider = widerSourceRange(source, { start: range.from, end: range.to }, lines, tree);
      return !wider ? range : range.anchor > range.head ? EditorSelection.range(wider.end, wider.start)
        : EditorSelection.range(wider.start, wider.end);
    });
    return EditorSelection.create(ranges, state.selection.mainIndex);
  }, apply);
}

const browserEverydayKeys = (buffer: Buffer) => [
  // The shortcut owns this key even when the selection has no line comment
  // syntax. Letting it fall through would let CodeMirror add block comments.
  { key: "Mod-/", run(view: EditorView) { editCodeMirrorLineComments(buffer, view); return true; } },
  { key: "Alt-ArrowUp", run: (view: EditorView) => runCodeMirrorEverydayCommand(buffer, view, "moveLinesUp") },
  { key: "Alt-ArrowDown", run: (view: EditorView) => runCodeMirrorEverydayCommand(buffer, view, "moveLinesDown") },
  { key: "Shift-Alt-ArrowDown", run: (view: EditorView) => runCodeMirrorEverydayCommand(buffer, view, "duplicateLines") },
  { key: "Mod-Shift-k", run: (view: EditorView) => runCodeMirrorEverydayCommand(buffer, view, "deleteLines") },
  { key: "Mod-i", run: (view: EditorView) => runCodeMirrorEverydayCommand(buffer, view, "expandSelection") },
];

function RustEditingInput({ buffer, pane }: { buffer: Buffer; pane: RustPane }) {
  useLayoutEffect(() => {
    const { surface } = pane;
    const input = surface.input;
    let leaveWithTab = false;
    // Keep one indentation unit while the draft is being edited. Indenting
    // all selected lines must not change what the inverse Shift-Tab removes.
    const unit = simpleIndent(buffer.base);
    surface.setInputPlanner(rustInputPlanner(buffer, pane, unit));
    const expansions = new SelectionExpansion(sameNativeSelection), lines = rustLineMap(surface);
    let expansionRequest = 0;
    let revision = buffer.sourceRevision, path = buffer.file.path;
    const observe = () => {
      if (buffer.sourceRevision !== revision || buffer.file.path !== path || surface.isComposing()) {
        expansions.clear();
        revision = buffer.sourceRevision;
        path = buffer.file.path;
      } else expansions.observe(surface.selection());
    };
    const run = (command: EverydayCommand) => {
      if (surface.isComposing() || currentRustSource(buffer) !== pane) return false;
      observe();
      const selection = surface.selection(), { text } = buffer;
      if (isLineCommand(command)) {
        if (buffer.readonly || buffer.saving) return false;
        const edit = lineCommandEdit(text, selection, lines, command);
        if (!edit) return true;
        const { change, target } = edit;
        return change.removed === change.inserted ? surface.selectRange(target) : surface.replaceMatches([change], target);
      }
      const request = ++expansionRequest;
      const apply = (target: RustNativeSelection) => surface.selectRange(target);
      const literate = usesLiteratePresentation(buffer);
      const expand = (range?: SyntaxSelection | null) => expansions.move(selection, true, () => {
        const tree = literate ? undefined : readEditorStructure(surface, text, path, selection.end + 10_000)?.tree;
        const wider = syntaxGrowth(text, selection.start, selection.end, range) ?? widerSourceRange(text, selection, lines, tree);
        if (wider) return { ...wider, direction: selection.direction === "backward" ? "backward" : "forward" };
      }, apply);
      if (command === "shrinkSelection") return expansions.move(selection, false, () => undefined, apply);
      if (!literate) return expand();
      const active = captureRustSourceSelection(buffer), { sourceRevision, file, namespace } = buffer;
      void readSyntaxGrowth(path, text, [{ from: selection.start, to: selection.end }]).then(result => {
        if (request === expansionRequest && active?.current() && buffer.sourceRevision === sourceRevision &&
            buffer.file === file && buffer.namespace === namespace && buffer.text === text && !buffer.resourceDeleted &&
            input.ownerDocument.activeElement === input) expand(result?.[0]);
      });
      return true;
    };
    rustEditorCommands.set(surface, run);
    const selectionEvents = ["select", "selectionchange", "compositionstart"];
    for (const event of selectionEvents) input.addEventListener(event, observe);
    const unsubscribe = buffer.subscribe(observe);
    const key = (event: KeyboardEvent) => {
      if (event.key === "Escape") { leaveWithTab = true; return; }
      if (["Shift", "Control", "Alt", "Meta"].includes(event.key)) return;
      const leave = leaveWithTab;
      leaveWithTab = false;
      if (event.defaultPrevented || event.isComposing || surface.isComposing() || currentRustSource(buffer) !== pane) return;
      const command = event.altKey && !event.ctrlKey && !event.metaKey
        ? event.key === "ArrowDown" ? (event.shiftKey ? "duplicateLines" : "moveLinesDown")
          : event.key === "ArrowUp" && !event.shiftKey ? "moveLinesUp" : undefined
        : (event.metaKey || event.ctrlKey) && !event.altKey
          ? event.key.toLowerCase() === "k" && event.shiftKey ? "deleteLines"
            : event.key.toLowerCase() === "i" && !event.shiftKey ? "expandSelection" : undefined
          : undefined;
      if (command) {
        if (run(command)) { event.preventDefault(); event.stopImmediatePropagation(); }
        return;
      }
      if (buffer.readonly) return;
      const tab = event.key === "Tab" && !event.altKey && !event.ctrlKey && !event.metaKey;
      const comment = event.key === "/" && !event.altKey && !event.shiftKey && (event.metaKey || event.ctrlKey);
      if (tab && leave || !tab && !comment) return;
      const selected = surface.selection();
      const applied = tab ? editRustIndent(buffer.text, surface, selected, unit, event.shiftKey) : editRustLineComments(buffer, surface, selected);
      if (applied) { event.preventDefault(); event.stopImmediatePropagation(); }
    };
    input.addEventListener("keydown", key);
    return () => {
      input.removeEventListener("keydown", key);
      for (const event of selectionEvents) input.removeEventListener(event, observe);
      unsubscribe();
      if (rustEditorCommands.get(surface) === run) rustEditorCommands.delete(surface);
      surface.setInputPlanner();
    };
  }, [buffer, pane]);
  return null;
}

// Both Rust hosts run Find through the active pane, including its edit lease
// and composition guard. The panel shares the mounted textarea's lifetime.
function RustDocumentBody({ buffer, host, active, openingText }: {
  buffer: Buffer; host: React.Ref<HTMLDivElement>; active?: RustPane; openingText?: string;
}) {
  const [findRequest, setFindRequest] = useState(0);
  useLayoutEffect(() => {
    if (!active) return;
    const show = () => setFindRequest(value => value + 1);
    openRustFind.set(buffer, show);
    const reveal = (path: string) => {
      if (path !== buffer.file.path || currentRustSource(buffer) !== active) return;
      const position = claimRevealPosition(path, buffer.text, active.surface.input);
      if (!position) return;
      const end = position.selectionEnd;
      if (position.restoreView) {
        void Promise.resolve(position.restoreView()).then(restored => { if (restored) position.onRevealed?.(); });
        return;
      }
      const revealed = active.surface.reveal(position.line - 1, position.character, end && {row: end.line - 1, character: end.character});
      if (revealed) position.onRevealed?.();
    };
    const stop = onRevealLine(reveal);
    reveal(buffer.file.path);
    return () => {
      stop();
      if (openRustFind.get(buffer) === show) openRustFind.delete(buffer);
    };
  }, [active, buffer]);
  return <div className="document-body" onKeyDownCapture={event => {
    if (!(event.metaKey || event.ctrlKey) || event.altKey || event.shiftKey || event.key.toLowerCase() !== "f") return;
    if (event.nativeEvent.isComposing) return;
    event.preventDefault();
    event.stopPropagation();
    openFind(buffer);
  }}>
    <div className="editor-row">
      <div className="simple-rust-source-host" data-markdown={usesLiteratePresentation(buffer) || undefined} ref={host}>
        {openingText !== undefined && <pre className="simple-rust-opening-preview">{openingText}</pre>}
        {active && <RustInlineLanguage buffer={buffer} pane={active} />}
        {active && <RustHover buffer={buffer} pane={active} />}
        {active && <RustDelimiters buffer={buffer} pane={active} />}
        {active && <RustOccurrences buffer={buffer} pane={active} />}
        {active && <RustSemanticNavigation buffer={buffer} pane={active} />}
        {active && <RustCaretLanguage buffer={buffer} pane={active} />}
        {active && <RustEditingInput buffer={buffer} pane={active} />}
      </div>
      {!buffer.transient && (active ? <Minimap buffer={buffer} rust={active} /> : <div className="minimap" aria-hidden="true" />)}
    </div>
    <WorkspaceMediaEmbeds buffer={buffer} />
    {!!findRequest && active && <RustFind buffer={buffer} pane={active} focusRequest={findRequest} close={() => {
      setFindRequest(0);
      focusSourceEditor(buffer);
    }} />}
  </div>;
}
</ui:copy>

## Find text outside the native input window

Find scans the exact workspace source already held by the buffer. Keep the
textarea bounded and select the match through its Rust snapshot. A match
may cross a search chunk, so extend each chunk far enough to check the
pattern and give ownership to the chunk containing the start. Yield after
a short scan and test the source, pane and command ticket before revealing
the result. Replace all scans non-overlapping matches from one source revision.
Submit them as one guarded draft edit and undo transaction. Keep the unchanged
gaps in the rope and out of the transfer and undo payloads. Group touching
literal matches into one source replacement per run. Split a run after a
match containing a selection endpoint so the existing caret translation
still lands after that match. Count changed matches independently of runs.
Select all matches applies the same revision and interaction proof, then
hands at most 256 separate ranges to the textarea surface. A regex match
keeps its original source boundaries when it crosses CRLF. Mount the
controls above the editor so opening Find cannot shift the document.

<ui:copy id="simple-browser-rust-find">
import type { RustRegexRequest, RustRegexResult } from "./RustFindWorker";

const RUST_FIND_INPUT_LIMIT = 1024;
const openRustFind = new WeakMap<Buffer, () => void>();

function beforeSplitScalar(source: string, offset: number) {
  const previous = source.charCodeAt(offset - 1);
  const next = source.charCodeAt(offset);
  return previous >= 0xd800 && previous <= 0xdbff && next >= 0xdc00 && next <= 0xdfff ? offset - 1 : offset;
}

function rustLiteralPattern(query: string, matchCase: boolean) {
  if (!query || query.length > RUST_FIND_INPUT_LIMIT || /[\uD800-\uDFFF]/u.test(query)) return;
  return new RegExp(query.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"), matchCase ? "gu" : "giu");
}

type FindRange = readonly [from: number, to: number, ceiling: number];

async function* rustFindChunks(source: string, query: string, ranges: readonly FindRange[],
                               backward: boolean, isCurrent: () => boolean) {
  const overlap = 2 * query.length;
  const step = Math.min(65_536, Math.floor(1_048_576 / query.length));
  let time = performance.now();
  for (const [from, to, ceiling] of ranges) {
    let edge = backward ? to : from;
    while (backward ? edge > from : edge < to) {
      if (!isCurrent()) return;
      const first = backward ? beforeSplitScalar(source, Math.max(from, edge - step)) : edge;
      const last = backward ? edge : beforeSplitScalar(source, Math.min(to, edge + step));
      const tail = Math.min(ceiling, last + overlap);
      yield { first, last, chunk: source.slice(first, beforeSplitScalar(source, tail)) };
      edge = backward ? first : last;
      if (performance.now() - time >= 7) {
        await new Promise<void>(resolve => setTimeout(resolve, 0));
        time = performance.now();
      }
    }
  }
}

async function findRustLiteral(source: string, query: string, selection: Span, backward: boolean, matchCase: boolean,
                               isCurrent: () => boolean): Promise<Span | undefined> {
  const pattern = rustLiteralPattern(query, matchCase);
  if (!pattern) return;
  const origin = backward ? selection.start : selection.end;
  const ranges: FindRange[] = backward
    ? [[0, origin, origin], [beforeSplitScalar(source, Math.max(0, origin - 2 * query.length)), source.length, source.length]]
    : [[origin, source.length, source.length], [0, origin, source.length]];
  for await (const { first, last, chunk } of rustFindChunks(source, query, ranges, backward, isCurrent)) {
    let found: Span | undefined;
    pattern.lastIndex = 0;
    for (let match = pattern.exec(chunk); match && first + match.index < last; match = pattern.exec(chunk)) {
      const start = first + match.index;
      found = { start, end: start + match[0].length };
      if (!backward) return found;
      // A previous match may overlap an earlier occurrence.
      pattern.lastIndex = match.index + ((chunk.codePointAt(match.index) ?? 0) > 0xffff ? 2 : 1);
    }
    if (found) return found;
  }
}

async function selectRustLiteralMatches(source: string, query: string, matchCase: boolean, isCurrent: () => boolean) {
  const pattern = rustLiteralPattern(query, matchCase);
  const ranges: Span[] = [];
  if (!pattern) return { kind: "selections" as const, ranges };
  let through = 0;
  for await (const { first, last, chunk } of rustFindChunks(source, query, [[0, source.length, source.length]], false, isCurrent)) {
    pattern.lastIndex = Math.max(0, through - first);
    for (let match = pattern.exec(chunk); match && first + match.index < last; match = pattern.exec(chunk)) {
      if (ranges.length === 256) return { kind: "error" as const, message: "Too many matches. Narrow your search." };
      const start = first + match.index;
      through = start + match[0].length;
      ranges.push({ start, end: through });
    }
  }
  return { kind: "selections" as const, ranges };
}

async function planRustReplacements(source: string, query: string, replacement: string, matchCase: boolean,
                                    selection: Span, isCurrent: () => boolean) {
  const changes: { at: number; removed: string; inserted: string }[] = [];
  const pattern = rustLiteralPattern(query, matchCase);
  let matches = 0, replaced = 0, through = 0;
  if (!pattern) return { matches, changes, replaced };
  let run: { start: number; end: number; count: number } | undefined;
  function flush() {
    if (!run) return;
    changes.push({ at: run.start, removed: source.slice(run.start, run.end), inserted: replacement.repeat(run.count) });
    run = undefined;
  }
  for await (const { first, last, chunk } of rustFindChunks(source, query, [[0, source.length, source.length]], false, isCurrent)) {
    // A match that crossed the preceding chunk boundary is already owned.
    pattern.lastIndex = Math.max(0, through - first);
    for (let match = pattern.exec(chunk); match && first + match.index < last; match = pattern.exec(chunk)) {
      const at = first + match.index;
      const removed = match[0];
      matches++;
      through = at + removed.length;
      if (removed === replacement) continue;
      replaced++;
      if (run && run.end !== at) flush();
      run ??= { start: at, end: at, count: 0 };
      run.end = through;
      run.count++;
      if ((at < selection.start && selection.start <= through) || (at < selection.end && selection.end <= through)) flush();
    }
  }
  if (isCurrent()) flush();
  return { matches, changes, replaced };
}

function runRustRegex(request: RustRegexRequest, signal: AbortSignal): Promise<RustRegexResult> {
  return new Promise(resolve => {
    if (signal.aborted) { resolve({ kind: "cancelled" }); return; }
    let worker: Worker;
    try { worker = new Worker(new URL("./RustFindWorker.ts", import.meta.url), { type: "module" }); }
    catch { resolve({ kind: "error", message: "Regular-expression search is unavailable." }); return; }
    const finish = (result: RustRegexResult) => {
      clearTimeout(timeout);
      signal.removeEventListener("abort", cancel);
      worker.terminate();
      resolve(result);
    };
    const cancel = () => finish({ kind: "cancelled" });
    const timeout = setTimeout(() => finish({ kind: "error", message: "The expression took too long. Try a simpler pattern." }), 3_000);
    signal.addEventListener("abort", cancel, { once: true });
    worker.onmessage = (event: MessageEvent<RustRegexResult>) => finish(event.data);
    worker.onerror = () => finish({ kind: "error", message: "Regular-expression search is unavailable." });
    try { worker.postMessage(request); }
    catch { finish({ kind: "error", message: "The source could not be sent to the search worker." }); }
  });
}

function RustFind({ buffer, pane, focusRequest, close }: { buffer: Buffer; pane: RustPane; focusRequest: number; close: () => void }) {
  const field = useRef<HTMLInputElement>(null);
  const ticket = useRef(0);
  const jobAbort = useRef<AbortController | undefined>(undefined);
  const [query, setQuery] = useState(() => {
    const {start, end} = pane.surface.selection();
    return end - start <= RUST_FIND_INPUT_LIMIT ? buffer.text.slice(start, end).replace(/[\r\n]/g, "") : "";
  });
  const [matchCase, setMatchCase] = useState(false);
  const [regex, setRegex] = useState(false);
  const [replacement, setReplacement] = useState("");
  const [status, setStatus] = useState("");
  const [match, setMatch] = useState<{ range: Span; source: string; revision: number }>();
  useLayoutEffect(() => {
    field.current?.focus({ preventScroll: true });
    field.current?.select();
  }, [focusRequest]);
  useLayoutEffect(() => () => { ticket.current++; jobAbort.current?.abort(); }, []);
  useLayoutEffect(() => () => jobAbort.current?.abort(), [buffer.sourceRevision]);
  const readonly = buffer.readonly || buffer.resourceDeleted || pane.surface.input.readOnly;
  const replaceable = !readonly && match?.revision === buffer.sourceRevision && match.source === buffer.text ? match : undefined;

  function stopSearch() {
    ticket.current++;
    jobAbort.current?.abort();
  }

  function invalidate() {
    stopSearch();
    setMatch(undefined);
    setStatus("");
  }

  function beginSearch() {
    stopSearch();
    const job = ticket.current;
    const source = buffer.text, revision = buffer.sourceRevision, activity = pane.surface.interaction;
    const abort = new AbortController();
    jobAbort.current = abort;
    const current = () => ticket.current === job && currentRustSource(buffer) === pane && source === buffer.text
      && revision === buffer.sourceRevision && activity === pane.surface.interaction && !abort.signal.aborted;
    return {
      source, revision, signal: abort.signal, current,
      mayApply() {
        if (ticket.current !== job) return false;
        if (current()) return true;
        setStatus("Source or selection changed. Find again.");
        return false;
      },
    };
  }

  async function find(backward: boolean) {
    if (!query || currentRustSource(buffer) !== pane) return;
    const selection = pane.surface.selection();
    const job = beginSearch();
    const skipEmpty = match?.source === job.source && match.revision === job.revision
      && match.range.start === selection.start && match.range.end === selection.end && selection.start === selection.end;
    setMatch(undefined);
    setStatus("Finding…");
    let range: Span | undefined;
    if (regex) {
      const result = await runRustRegex({ kind: "find", source: job.source, pattern: query,
        matchCase, selection, backward, skipEmpty }, job.signal);
      if (!job.mayApply()) return;
      if (result.kind === "error") { setStatus(result.message); return; }
      if (result.kind !== "match") return;
      range = result.range;
    } else {
      range = await findRustLiteral(job.source, query, selection, backward, matchCase, job.current);
      if (!job.mayApply()) return;
    }
    if (!range) { setStatus("No matches."); return; }
    if (!pane.surface.selectRange(range)) { setStatus("Finish the current edit, then find again."); return; }
    setMatch({ range, source: job.source, revision: job.revision });
    const location = pane.surface.position();
    setStatus(location ? `Match ending at line ${location.line + 1}, column ${location.character + 1}.` : "Match selected.");
  }

  async function selectAll() {
    if (!query || readonly || buffer.liveRoom || buffer.saving || currentRustSource(buffer) !== pane) return;
    const job = beginSearch();
    setMatch(undefined);
    setStatus("Finding matches…");
    const result = regex
      ? await runRustRegex({ kind: "selectAll", source: job.source, pattern: query, matchCase }, job.signal)
      : await selectRustLiteralMatches(job.source, query, matchCase, job.current);
    if (!job.mayApply() || buffer.readonly || buffer.resourceDeleted || buffer.saving) return;
    if (result.kind === "error") { setStatus(result.message); return; }
    if (result.kind !== "selections") return;
    if (!result.ranges.length) { setStatus("No matches."); return; }
    if (!pane.surface.selectMatches(result.ranges)) { setStatus("Finish the current edit, then find again."); return; }
    close();
  }

  async function replaceAll() {
    if (!query || readonly || currentRustSource(buffer) !== pane) return;
    const job = beginSearch();
    const selection = pane.surface.selection();
    setMatch(undefined);
    setStatus("Finding matches…");
    let result: RustRegexResult | ({ kind: "replacements" } & Awaited<ReturnType<typeof planRustReplacements>>);
    try {
      result = regex
        ? await runRustRegex({ kind: "replaceAll", source: job.source, pattern: query, matchCase, replacement }, job.signal)
        : { kind: "replacements" as const, ...await planRustReplacements(job.source, query, replacement, matchCase, selection, job.current) };
    } catch (error) {
      if (!(error instanceof RangeError)) throw error;
      if (job.mayApply()) setStatus("The replacement is too large for this editor.");
      return;
    }
    if (!job.mayApply() || buffer.readonly || buffer.resourceDeleted) return;
    if (result.kind === "error") { setStatus(result.message); return; }
    if (result.kind !== "replacements") return;
    if (!result.matches) { setStatus("No matches."); return; }
    const { changes } = result;
    if (!changes.length) { setStatus("Matches already use the replacement text."); return; }
    if (!pane.surface.replaceMatches(changes)) { setStatus("The replacement could not be applied. Find again."); return; }
    const replaced = "replaced" in result ? result.replaced : changes.length;
    setStatus(replaced === 1 ? "Replaced 1 match." : `Replaced ${replaced} matches.`);
  }

  async function replace() {
    if (!replaceable || currentRustSource(buffer) !== pane) return;
    const {range, source} = replaceable;
    const selection = pane.surface.selection();
    if (selection.start !== range.start || selection.end !== range.end) {
      invalidate();
      setStatus("Selection changed. Find the match again.");
      return;
    }
    let text = replacement;
    if (regex) {
      const job = beginSearch();
      setStatus("Preparing replacement…");
      const result = await runRustRegex({ kind: "replace", source, pattern: query, matchCase,
        replacement, selection: range }, job.signal);
      if (!job.mayApply() || buffer.readonly || buffer.resourceDeleted) return;
      if (result.kind === "error") { setStatus(result.message); return; }
      if (result.kind !== "replacements" || !result.matches) { setStatus("Find the match again."); return; }
      if (!result.changes.length) { setStatus("The match already uses the replacement text."); return; }
      text = result.changes[0].inserted;
    }
    if (pane.surface.replaceMatch(range, source.slice(range.start, range.end), text)) {
      invalidate();
      setStatus("Replaced match.");
    }
  }

  return <div className="simple-rust-find" role="dialog" aria-label="Find in document"
    onKeyDown={event => { if (event.key === "Escape") { event.preventDefault(); event.stopPropagation(); close(); } }}>
    <div>
      <input aria-label="Find" placeholder="Find" ref={field} maxLength={RUST_FIND_INPUT_LIMIT} value={query}
        onChange={event => { invalidate(); setQuery(event.target.value); }}
        onKeyDown={event => { if (event.key === "Enter" && !event.nativeEvent.isComposing) { event.preventDefault(); void find(event.shiftKey); } }} />
      <button type="button" disabled={!query} onClick={() => void find(true)}>Previous match</button>
      <button type="button" disabled={!query} onClick={() => void find(false)}>Next match</button>
      <button type="button" aria-label="Close document find" onClick={close}>×</button>
    </div>
    <div>
      <label><input type="checkbox" checked={matchCase} onChange={event => { invalidate(); setMatchCase(event.target.checked); }} />Match case</label>
      <label><input type="checkbox" checked={regex} onChange={event => { invalidate(); setRegex(event.target.checked); }} />Regular expression</label>
      {!readonly && !buffer.liveRoom && <button type="button" disabled={!query || buffer.saving}
        onClick={() => void selectAll()}>Select all matches</button>}
      {!readonly && <>
        <input aria-label="Replace" placeholder="Replace" value={replacement} onChange={event => { stopSearch(); setReplacement(event.target.value); setStatus(""); }} />
        <button type="button" disabled={!replaceable} onClick={() => void replace()}>Replace match</button>
        <button type="button" disabled={!query} onClick={() => void replaceAll()}>Replace all</button>
      </>}
    </div>
    {status && <span role="status">{status}</span>}
  </div>;
}
</ui:copy>

## Index rich content on a worker

The Rust browser surface mounts the readable source before it requests rich
content. Scan a complete revision in a disposable worker so the document
namespace, fences and verbatim blocks stay meaningful even when their opening
markers are far outside the viewport. A new revision or a closed pane terminates
the old scan. The pane checks the returned revision before it uses the sorted
source spans and projects only matching visible rows.
Keep standalone actions indexed by authored rows. Inline formulas and
marks use source offsets from the visible display lines. A single author
line can wrap across several screens without decoding or mounting the
inline records on the other continuations.
Transfer offsets and encoded records as buffers. The UI searches the
offsets and decodes the visible records on demand. A table that is already
open looks up its exact replacement by offset before enabling cell edits.
Encode groups of records together on the worker. A literal newline marks
each record boundary because JSON escapes newlines inside the record. This
keeps UTF-8 offsets exact without invoking the encoder for every preview.

Record diagram offsets without copying bodies back to the UI. The gutter
loads the chosen renderer when the reader opens a diagram and gives it the
body from that exact revision. Graph edits and workspace links use the
mounted source surface's guards.
Code-model diagrams use the existing read-only graph and workspace provider.
Run `python3 scripts/test-simple-browser.py --rust-code-model-only` with the
TypeScript provider's locked dependencies installed. The witness holds a real
provider response while revealing source and then reopens the diagram and
follows its linked source node.

Collect emphasis and inline code from the same parsed source. The worker
excludes marks that overlap a richer item so two renderers cannot mask the
same bytes. The pane projects only measured visible marks. Local selection,
peer presence and composition reveal their exact delimiters in the native
field. Tables and prose styling can attach as soon as the index arrives.
An equation loads its renderer independently when its preview mounts.
Publish the rich spans before classifying paragraphs. Tables and equations
can open while the wrapping pass traverses the whole document. Its second reply
preserves hard breaks, fenced code and contextual block rows. Both replies
must match the editor's current source revision. When wrapping changes the
display, remeasure the same previews at their new screen positions.

For large files, publish complete opening rows through the same rich reader
before the full scan builds exact source ranges. Stop at a blank row and
defer opening front matter. The rail remembers whether a result came from
the opening scan. A table popover can stay open when the exact report
confirms the same range, but cell, formatting and diagram writes stay guarded
until that report arrives. Paragraph wrapping still comes independently.

<ui:copy id="simple-browser-rust-rich-worker">
import { isFileReferenceLine } from "../lib/mdLinks";
import { parseHickDoc, proseCodeFences, proseFileReferences, verbatimRanges, type InlineMark } from "../editor/hickDoc";
import type { Span } from "../../examples/rust-editor/buffer";
import { loadHickLang } from "../editor/hickLang";
import { markdownTableBlocks } from "../editor/markdownTables";
import { mathSpans, type MathSpan } from "../lib/math";

export type RustEquation = MathSpan & { kind: "equation" };
export type RustTable = { kind: "table"; from: number; to: number; contentFrom: number; markdown: boolean; attrs: Record<string, string> };
export type RustDiagram = { kind: "diagram"; from: number; to: number; contentFrom: number; contentTo: number; renderer: string };
export type RustPatch = { kind: "patch"; id: string; from: number; to: number; contentFrom: number; contentTo: number };
export type RustRichItem = RustEquation | RustTable | RustDiagram | RustPatch;
export type RustMark = { from: number; to: number; contentFrom: number; contentTo: number; style: InlineMark["kind"] | "link"; href?: string };
type RustRichItems = { items: RustRichItem[]; marks: RustMark[] };
export type RustRichEntries = {
  starts: Uint32Array<ArrayBuffer>;
  offsets: Uint32Array<ArrayBuffer>;
  bytes: Uint8Array<ArrayBuffer>;
};
export type RustRichIndex = { items: RustRichEntries; inlines: RustRichEntries; marks: RustRichEntries };
export type RustRichReply = { kind: "opening"; index: RustRichIndex }
  | { kind: "index"; index: RustRichIndex }
  | { kind: "paragraphs"; paragraphs?: Span[] };

async function proseParagraphs(source: string, excluded: [number, number][]): Promise<Span[]> {
  if (!source.includes("\n")) return [];
  const { markdownLanguage } = await import("@codemirror/lang-markdown");
  const yaml = /^(?:\uFEFF)?---[ \t]*\r?\n/.exec(source);
  if (yaml) {
    const rest = source.slice(yaml[0].length);
    const close = /^(?:---|\.\.\.)[ \t]*(?:\r?\n|$)/m.exec(rest);
    excluded.push([0, close ? yaml[0].length + close.index + close[0].length : source.length]);
  }
  excluded.sort(([a], [b]) => a - b);
  let until = 0;
  const parts: string[] = [];
  for (const [start, end] of excluded) {
    if (end <= until) continue;
    if (start > until) parts.push(source.slice(until, start));
    parts.push(source.slice(Math.max(start, until), end).replace(/[^\r\n]/g, " "));
    until = end;
  }
  const reading = until ? parts.join("") + source.slice(until) : source;
  const paragraphs: Span[] = [];
  let exclusion = 0;
  markdownLanguage.parser.parse(reading).iterate({ enter(node) {
    if (node.name !== "Paragraph" || node.node.parent?.name !== "Document") return;
    if (source.lastIndexOf("\n", node.from - 1) + 1 !== node.from) return false;
    while (excluded[exclusion]?.[1] <= node.from) exclusion++;
    if (excluded[exclusion]?.[0] < node.to) return false;
    const tail = source.indexOf("\n", node.to);
    const physicalEnd = tail === -1 ? source.length : tail - Number(source[tail - 1] === "\r");
    if (/[^ \t]/.test(source.slice(node.to, physicalEnd))) return false;
    const paragraph = source.slice(node.from, physicalEnd);
    if (!paragraph.includes("\n")) return false;
    // A multiline code span or link carries authored structure across its newline.
    let sensitive = false;
    node.node.toTree().iterate({ enter(child) {
      if (["InlineCode", "Link", "Image", "HTMLTag"].includes(child.name)
        && paragraph.slice(child.from, child.to).includes("\n")) sensitive = true;
    } });
    if (sensitive) return false;
    let first = node.from, lines = 0, last = node.from;
    for (const match of paragraph.matchAll(/([^\r\n]*)(\r?\n|$)/g)) {
      if (!match[1] && !match[2]) break;
      const start = node.from + match.index;
      const end = start + match[1].length;
      if (isFileReferenceLine(match[1])) {
        if (lines > 1) paragraphs.push({ start: first, end: last });
        first = end + match[2].length;
        lines = 0;
        continue;
      }
      if (lines === 16 || end - first > 2048) {
        if (lines > 1) paragraphs.push({ start: first, end: last });
        first = start;
        lines = 0;
      }
      last = end;
      lines++;
      const hardBreak = / {2,}$/.test(match[1]) || (/\\+$/.exec(match[1])?.[0].length ?? 0) % 2 === 1;
      if (hardBreak) {
        if (lines > 1) paragraphs.push({ start: first, end: last });
        first = end + match[2].length;
        lines = 0;
      }
    }
    if (lines > 1) paragraphs.push({ start: first, end: last });
    return false;
  } });
  return paragraphs;
}

async function read(source: string, prose: boolean): Promise<{ index: RustRichItems; excluded: [number, number][] }> {
  if (!/[@|$`*_]|:(?:math|table|diagram|patch)\b/.test(source) && !(prose && source.includes("<") && source.includes(":"))) {
    return { index: { items: [], marks: [] }, excluded: [] };
  }
  await loadHickLang();
  const structure = parseHickDoc(source);
  const skip: [number, number][] = [
    ...verbatimRanges(structure.blocks),
    ...proseCodeFences(structure, source).map(fence => [fence.from, fence.to] as [number, number]),
    ...structure.inline.filter(mark => mark.kind === "code").map(mark => [mark.openFrom, mark.closeTo] as [number, number]),
  ];
  const spans: RustRichItem[] = [];
  let offset = 0;
  function readProse(end: number) {
    if (end <= offset) return;
    for (const span of mathSpans(source.slice(offset, end))) {
      spans.push({ ...span, kind: "equation", from: offset + span.from, to: offset + span.to });
    }
  }
  for (const [start, end] of skip.sort(([a], [b]) => a - b)) {
    readProse(start);
    offset = Math.max(offset, end);
  }
  readProse(source.length);
  for (const block of structure.blocks) {
    if (block.name === "math" && block.close) {
      spans.push({ kind: "equation", from: block.from, to: block.to, display: true, source: source.slice(block.contentFrom, block.contentTo) });
    } else if (block.name === "table" && block.close) {
      spans.push({ kind: "table", from: block.from, to: block.contentTo, contentFrom: block.contentFrom, markdown: false, attrs: block.attrs });
    } else if (block.name === "diagram" && block.close) {
      spans.push({ kind: "diagram", from: block.from, to: block.to, contentFrom: block.contentFrom, contentTo: block.contentTo,
        renderer: block.attrs.renderer ?? "mermaid" });
    } else if (block.name === "patch" && block.close && block.attrs.id) {
      spans.push({ kind: "patch", id: block.attrs.id, from: block.from, to: block.to,
        contentFrom: block.contentFrom, contentTo: block.contentTo });
    }
  }
  const markdownTables = source.includes("|") ? markdownTableBlocks(structure, source) : [];
  for (const block of markdownTables) {
    spans.push({ kind: "table", from: block.from, to: block.to, contentFrom: block.from, markdown: true, attrs: block.attrs });
  }
  const items = spans.sort((a, b) => a.from - b.from);
  const references = source.includes("@") ? proseFileReferences(source, skip) : [];
  const marks: RustMark[] = references.map(({ from, to, target }) =>
    ({ from, to, contentFrom: from, contentTo: to, style: "link", href: target }));
  let reference = 0;
  let item = 0;
  let coveredUntil = 0;
  for (const mark of structure.inline) {
    while (item < items.length && items[item].from < mark.closeTo) {
      coveredUntil = Math.max(coveredUntil, items[item++].to);
    }
    while (references[reference]?.to <= mark.openFrom) reference++;
    if (coveredUntil <= mark.openFrom && !(references[reference]?.from < mark.closeTo)) {
      marks.push({ from: mark.openFrom, to: mark.closeTo, contentFrom: mark.from, contentTo: mark.to, style: mark.kind });
    }
  }
  const excluded: [number, number][] = prose ? [
    ...verbatimRanges(structure.blocks), ...structure.tags.map(tag => [tag.from, tag.to] as [number, number]),
    ...items.filter(item => item.kind !== "equation" || item.display).map(item => [item.from, item.to] as [number, number]),
  ] : [];
  marks.sort((a, b) => a.from - b.from);
  return { index: { items, marks }, excluded };
}

function completeOpening(source: string): string {
  const limit = 32_768;
  if (source.length <= limit) return "";
  const head = source.slice(0, limit);
  if (/^(?:\uFEFF)?---[ \t]*\r?\n/.test(head)) return "";
  let complete = 0;
  let start = 0;
  for (let row = 0; row < 128; row++) {
    const newline = head.indexOf("\n", start);
    if (newline < 0) break;
    if (!head.slice(start, newline).trim()) complete = newline + 1;
    start = newline + 1;
  }
  return head.slice(0, complete);
}

const worker = self as unknown as {
  addEventListener(type: "message", listener: (event: MessageEvent<{ source: string; prose: boolean }>) => void): void;
  postMessage(reply: RustRichReply, transfer?: ArrayBuffer[]): void;
};

const richEncoder = new TextEncoder();

function encodeRustEntries(entries: readonly { from: number }[]): RustRichEntries {
  const starts = new Uint32Array(entries.length);
  const offsets = new Uint32Array(entries.length + 1);
  let bytes = new Uint8Array(Math.min(entries.length * 96, 1024 * 1024));
  let used = 0;
  for (let at = 0; at < entries.length;) {
    const first = at;
    const records: string[] = [];
    let units = 0;
    while (at < entries.length && units < 128 * 1024) {
      const entry = entries[at];
      const record = JSON.stringify(entry);
      starts[at++] = entry.from;
      records.push(record);
      units += record.length + 1;
    }
    const encoded = richEncoder.encode(records.join("\n") + "\n");
    const end = used + encoded.length;
    if (end > bytes.length) {
      const grown = new Uint8Array(Math.max(end, bytes.length * 2));
      grown.set(bytes);
      bytes = grown;
    }
    bytes.set(encoded, used);
    let next = 0;
    for (let row = first; row < at; row++) {
      next = encoded.indexOf(0x0a, next) + 1;
      offsets[row + 1] = used + next;
    }
    used = end;
  }
  return { starts, offsets, bytes: bytes.subarray(0, used) };
}

function publishRustIndex(kind: "opening" | "index", reading: RustRichItems) {
  const blocks: RustRichItem[] = [], inlineEquations: RustEquation[] = [];
  for (const item of reading.items) {
    if (item.kind === "equation" && !item.display) inlineEquations.push(item);
    else blocks.push(item);
  }
  const items = encodeRustEntries(blocks);
  const inlines = encodeRustEntries(inlineEquations);
  const marks = encodeRustEntries(reading.marks);
  worker.postMessage({ kind, index: { items, inlines, marks } }, [
    items.starts.buffer, items.offsets.buffer, items.bytes.buffer,
    inlines.starts.buffer, inlines.offsets.buffer, inlines.bytes.buffer,
    marks.starts.buffer, marks.offsets.buffer, marks.bytes.buffer,
  ]);
}

worker.addEventListener("message", async ({ data }) => {
  const prefix = completeOpening(data.source);
  if (prefix) {
    const opening = await read(prefix, false).catch(() => undefined);
    if (opening && (opening.index.items.length || opening.index.marks.length)) {
      publishRustIndex("opening", opening.index);
    }
  }
  const result = await read(data.source, data.prose).catch(() => undefined);
  publishRustIndex("index", result?.index ?? { items: [], marks: [] });
  if (data.prose) {
    const paragraphs = result && await proseParagraphs(data.source, result.excluded).catch(() => undefined);
    worker.postMessage({ kind: "paragraphs", paragraphs });
  }
});
</ui:copy>

<ui:file path="apps/web/src/simple/RustRichWorker.ts"><ui:paste select="#simple-browser-rust-rich-worker"/></ui:file>

## Run regular expressions away from the editor

Regular expressions can cross any search chunk and may take an unpredictable
amount of time. Run the full snapshot in a disposable worker. The editor can
cancel on a new request and can stop a worker that exceeds its time limit.
Even a completed result must carry the current editor and source lease before
it can select or edit anything.

The expression sees one newline for CRLF, like the standard browser source
pane. Keep a sparse list of removed carriage returns so every match and
capture can be mapped to the original UTF-16 indices. Replacement captures
copy their exact authored bytes, including mixed line endings.

<ui:copy id="simple-browser-rust-regex-worker">
import type { Span } from "../../examples/rust-editor/buffer";

type Common = { source: string; pattern: string; matchCase: boolean };
export type RustRegexRequest = Common & (
  | { kind: "find"; selection: Span; backward: boolean; skipEmpty: boolean }
  | { kind: "replace"; replacement: string; selection: Span }
  | { kind: "replaceAll"; replacement: string }
  | { kind: "selectAll" }
);

export type RegexChange = { at: number; removed: string; inserted: string };
export type RustRegexResult =
  | { kind: "match"; range?: Span }
  | { kind: "replacements"; matches: number; changes: RegexChange[] }
  | { kind: "selections"; ranges: Span[] }
  | { kind: "error"; message: string }
  | { kind: "cancelled" };

function preceding(sorted: readonly number[], boundary: number) {
  let low = 0, high = sorted.length;
  while (low < high) {
    const middle = (low + high) >>> 1;
    if (sorted[middle] < boundary) low = middle + 1;
    else high = middle;
  }
  return low;
}

function logicalText(source: string) {
  const physicalCR: number[] = [], logicalBreaks: number[] = [];
  const text = source.replace(/\r\n/g, (_, offset: number) => {
    logicalBreaks.push(offset - physicalCR.length);
    physicalCR.push(offset);
    return "\n";
  });
  return {
    text,
    toSource: (offset: number) => offset + preceding(logicalBreaks, offset),
    toLogical: (offset: number) => offset - preceding(physicalCR, offset),
  };
}

type LogicalText = ReturnType<typeof logicalText>;

function next(pattern: RegExp, text: string) {
  const match = pattern.exec(text);
  if (match && !match[0]) {
    pattern.lastIndex += (text.codePointAt(pattern.lastIndex) ?? 0) > 0xffff ? 2 : 1;
  }
  return match;
}

function sourceRange(logical: LogicalText, match: RegExpExecArray): Span {
  return { start: logical.toSource(match.index), end: logical.toSource(match.index + match[0].length) };
}

function find(pattern: RegExp, logical: LogicalText, request: Extract<RustRegexRequest, {kind: "find"}>): Span | undefined {
  const { selection, backward, skipEmpty } = request;
  const origin = backward ? selection.start : selection.end;
  const excluded = (range: Span) => skipEmpty && range.start === origin && range.end === origin;
  if (!backward) {
    pattern.lastIndex = logical.toLogical(origin);
    for (let match = next(pattern, logical.text); match; match = next(pattern, logical.text)) {
      const range = sourceRange(logical, match);
      if (range.start >= origin && !excluded(range)) return range;
    }
  }
  pattern.lastIndex = 0;
  let last: Span | undefined;
  let previous: Span | undefined;
  for (let match = next(pattern, logical.text); match; match = next(pattern, logical.text)) {
    const range = sourceRange(logical, match);
    if (excluded(range)) continue;
    if (!backward) return range;
    if (range.end <= origin) previous = range;
    else if (previous) return previous;
    last = range;
  }
  return previous ?? last;
}

function expandReplacement(template: string, source: string, logical: LogicalText,
                           match: RegExpExecArray, newline: string): string {
  const capture = (indices: [number, number] | undefined) =>
    indices === undefined ? "" : source.slice(logical.toSource(indices[0]), logical.toSource(indices[1]));
  return template.replace(/\\([nrt\\])|\$([$&]|\d+|<[^>]+>)/g, (token, escape: string | undefined, group: string | undefined) => {
    if (escape) return escape === "n" ? newline : escape === "r" ? "\r" : escape === "t" ? "\t" : "\\";
    if (group === "$") return "$";
    if (group === "&") return capture(match.indices?.[0]);
    if (group?.startsWith("<")) {
      const name = group.slice(1, -1);
      return match.indices?.groups && Object.hasOwn(match.indices.groups, name) ? capture(match.indices.groups[name]) : token;
    }
    if (group) for (let length = group.length; length > 0; length--) {
      const number = Number(group.slice(0, length));
      if (number > 0 && number < match.length) return capture(match.indices?.[number]) + group.slice(length);
    }
    return token;
  });
}

function run(request: RustRegexRequest): RustRegexResult {
  let pattern: RegExp;
  try { pattern = new RegExp(request.pattern, request.matchCase ? "dgmu" : "dgimu"); }
  catch (error) { return { kind: "error", message: error instanceof Error ? error.message : "Invalid regular expression." }; }

  const { source } = request;
  const logical = logicalText(source);
  if (request.kind === "find") return { kind: "match", range: find(pattern, logical, request) };
  if (request.kind === "selectAll") {
    const ranges: Span[] = [];
    for (let match = next(pattern, logical.text); match; match = next(pattern, logical.text)) {
      if (ranges.length === 256) return { kind: "error", message: "Too many matches. Narrow your search." };
      ranges.push(sourceRange(logical, match));
    }
    return { kind: "selections", ranges };
  }

  const newline = source.charCodeAt(source.indexOf("\n") - 1) === 13 ? "\r\n" : "\n";
  const changes: RegexChange[] = [];
  let matches = 0;
  if (request.kind === "replace") pattern.lastIndex = logical.toLogical(request.selection.start);
  for (let match = next(pattern, logical.text); match; match = next(pattern, logical.text)) {
    const range = sourceRange(logical, match);
    if (request.kind === "replace" && (range.start !== request.selection.start || range.end !== request.selection.end)) break;
    matches++;
    const removed = source.slice(range.start, range.end);
    const inserted = expandReplacement(request.replacement, source, logical, match, newline);
    if (removed !== inserted) changes.push({ at: range.start, removed, inserted });
    if (request.kind === "replace") break;
  }
  return { kind: "replacements", matches, changes };
}

const worker = self as unknown as {
  addEventListener(type: "message", listener: (event: MessageEvent<RustRegexRequest>) => void): void;
  postMessage(result: RustRegexResult): void;
};
worker.addEventListener("message", event => {
  try { worker.postMessage(run(event.data)); }
  catch { worker.postMessage({ kind: "error", message: "The expression could not be evaluated." }); }
});
</ui:copy>

<ui:file path="apps/web/src/simple/RustFindWorker.ts"><ui:paste select="#simple-browser-rust-regex-worker"/></ui:file>

## Prepare large source openings off the main thread

Validate before encoding so an isolated UTF-16 surrogate cannot be
silently replaced. Transfer the bytes to the editor without copying them
between threads.

<ui:copy id="simple-browser-rust-source-open-worker">
const worker = self as unknown as {
  onmessage: ((event: MessageEvent<string>) => void) | null;
  postMessage(bytes: Uint8Array | null, transfer?: Transferable[]): void;
};
worker.onmessage = ({ data }) => {
  if (/[\uD800-\uDFFF]/u.test(data)) {
    worker.postMessage(null);
    return;
  }
  const bytes = new TextEncoder().encode(data);
  worker.postMessage(bytes, [bytes.buffer]);
};
export {};
</ui:copy>

<ui:file path="apps/web/src/simple/RustSourceOpenWorker.ts"><ui:paste select="#simple-browser-rust-source-open-worker"/></ui:file>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

## Bind desktop language offers to a native caret

The native source control covers the workspace WebView. Keep provider requests
in the workspace and draw their results in the native control. A source revision
identifies the delivered draft. A separate caret sequence invalidates pending
work on movement, dismissal and focus loss without changing that draft.
Fetch occurrences and signature help independently of completion. An
occurrence reply carries only marks so it cannot repaint the completion
popup. It uses the same caret and source proof as the other replies.
Explicit navigation queries use the native popup at the captured caret.
The workspace retains the provider locations; each native row returns
an index. A selected destination goes through the same guarded workspace
open and navigation history as a browser result.
After resolving a choice,
pass the guarded edit plan back to the native history as a single batch.
Resolve documentation for the highlighted row with its original provider token.
A routed offer carries the child provider’s resolve support. Reach the
workspace-wide capability only when the offer has no marker. Inline rows
from a child without resolve support can prepare commit keys immediately.
Prepare commit keys only for the still-highlighted row. A snippet that needs
clipboard context waits for explicit acceptance, which can request it. Preview
replies cannot replace a different row's documentation.
Read semantic colours independently of caret requests. Keep their source
revision and provider identity through the reply. Delimiter reads share
the browser grammar and retire with the caret ticket.

Inlay hints follow the native viewport and the Edit menu setting. Keep a request
bound to the visible source rows so a reply for the old viewport cannot replace
the new one. Moving the caret within the same rows keeps the pending request.
Diagnostic publications arrive independently. Run the source check before
passing their ranges to the native pane and let it retain a matching snapshot.

<ui:copy id="simple-desktop-caret-language">
type DesktopSourceReading = () => { revision: number; text: string; writable: boolean } | undefined;

function attachDesktopDiagnostics(bridge: DesktopSourceBridge, id: string,
  readLanguage: () => ReturnType<typeof useSimpleLanguage>, readSource: DesktopSourceReading) {
  if (!bridge.presentDiagnostics) return;
  const present = bridge.presentDiagnostics.bind(bridge);
  let previous: { revision: number; diagnostics: LspDiagnostic[]; bound?: string; ready: boolean;
    provider: ReturnType<typeof useSimpleLanguage>["client"] } | undefined;
  return () => {
    const source = readSource();
    if (!source) { previous = undefined; return; }
    const { diagnostics, diagnosticSource: bound, ready, client: provider } = readLanguage();
    if (previous?.revision === source.revision && previous.diagnostics === diagnostics &&
        previous.bound === bound && previous.ready === ready && previous.provider === provider) return;
    const sameProvider = previous?.provider === provider;
    previous = { revision: source.revision, diagnostics, bound, ready, provider };
    const marks = ready ? sourceDiagnosticMarks(source.text, diagnostics, bound) : [];
    // An unbound report can become positioned after its digest is checked.
    // While it waits, retain the last proven report for the current draft.
    if (sameProvider && ready && diagnostics.length && !marks.length && bound !== source.text) return;
    present(id, source.revision, marks);
  };
}

function attachDesktopInlayHints(bridge: DesktopSourceBridge, id: string, buffer: Buffer,
  readLanguage: () => ReturnType<typeof useSimpleLanguage>, readSource: DesktopSourceReading,
  readView: () => DesktopViewport | undefined, settings: HTMLElement) {
  if (!bridge.presentInlayHints) return;
  const present = bridge.presentInlayHints.bind(bridge);
  const enabled = () => settings.dataset.editorInlayHints !== "off";
  let active: { revision: number; text: string; file: Buffer["file"]; namespace: Buffer["namespace"];
    provider: NonNullable<ReturnType<typeof useSimpleLanguage>["client"]>; uri: string } | undefined;
  let project: ReturnType<typeof sourceInlayViewport> | undefined;
  let viewport: [number, number] | undefined;
  let stop = () => {};
  let timer: ReturnType<typeof setTimeout> | undefined;
  let ticket = 0;

  function request() {
    clearTimeout(timer);
    const generation = ++ticket;
    const reading = active, rows = viewport;
    if (!reading || !rows) return;
    const {provider, uri, revision, text, file, namespace} = reading;
    if (!provider.serverCapabilities?.inlayHintProvider) { present(id, revision, []); return; }
    const current = () => active === reading && ticket === generation && enabled() &&
      readSource()?.revision === revision && buffer.text === text && buffer.file === file &&
      buffer.namespace === namespace && readLanguage().client === provider && readLanguage().uri === uri && readLanguage().ready;
    timer = setTimeout(async () => {
      if (!current()) return;
      const projection = (project ??= sourceInlayViewport(text))(...rows);
      if (!projection) return;
      const response = await provider.inlayHints(uri, projection.range).catch(() => null);
      if (current() && Array.isArray(response)) present(id, revision, projection.rows(response));
    }, 100);
  }

  function refresh() {
    const source = readSource(), view = readView(), {client: provider, ready, uri} = readLanguage();
    const {file, namespace} = buffer;
    const eligible = source && provider && ready && enabled() && sameDocumentUri(uri, documentUri(file.path));
    const previous = active;
    if (!eligible || previous?.revision !== source.revision || previous.text !== source.text ||
        previous.file !== file || previous.namespace !== namespace || previous.provider !== provider || previous.uri !== uri) {
      clearTimeout(timer);
      stop();
      stop = () => {};
      active = undefined;
      project = undefined;
      viewport = undefined;
      if (previous && source) present(id, source.revision, []);
      if (!eligible) return;
      active = { revision: source.revision, text: source.text, file, namespace, provider, uri };
      stop = provider.onServerCapabilities(request);
    }
    const first = view?.firstVisible, bottom = view?.lastVisible;
    if (first === undefined || bottom === undefined || !Number.isSafeInteger(first) || !Number.isSafeInteger(bottom) ||
        first < 0 || bottom < first) {
      if (viewport) { viewport = undefined; request(); }
      return;
    }
    const last = Math.min(bottom, first + 511);
    if (viewport?.[0] === first && viewport[1] === last) return;
    viewport = [first, last];
    request();
  }
  const settingsObserver = new MutationObserver(refresh);
  settingsObserver.observe(settings, { attributeFilter: ["data-editor-inlay-hints"] });
  return { refresh, dispose() { active = undefined; clearTimeout(timer); stop(); settingsObserver.disconnect(); } };
}

// Native hosts paint ranges from a delivered revision and send back a hit
// offset. Resolve the destination here, from the same text and current path.
function attachDesktopFileReferences(bridge: DesktopSourceBridge, id: string, buffer: Buffer,
  readSource: () => { revision: number; text: string } | undefined) {
  if (!bridge.presentFileReferences || !bridge.fileReferenceRequested) return;
  let previous: (NonNullable<ReturnType<typeof readSource>> & { path: string }) | undefined;
  let projection: ReturnType<typeof import("../editor/hickDoc")["proseFileReferences"]> = [];
  let load: Promise<typeof import("../editor/hickDoc")> | undefined;
  let disposed = false;
  function refresh() {
    const source = readSource();
    const path = buffer.file.path;
    if (!source || previous?.revision === source.revision && previous.text === source.text && previous.path === path) return;
    const reading = { ...source, path };
    previous = reading;
    projection = [];
    if (!/\.(md|markdown)$/i.test(path) || !source.text.includes("@")) {
      bridge.presentFileReferences?.(id, source.revision, []);
      return;
    }
    load ??= Promise.all([import("../editor/hickDoc"), loadHickLang()]).then(([links]) => links);
    void load.then(({ proseFileReferences }) => {
      const current = readSource();
      if (disposed || previous !== reading || current?.revision !== source.revision ||
          current.text !== source.text || buffer.file.path !== path) return;
      projection = proseFileReferences(source.text).filter(link => workspaceLinkTarget(link.target, path)).slice(0, 4096);
      bridge.presentFileReferences?.(id, source.revision, projection.map(({ from, to }) => [from, to]));
    }).catch(() => { /* Keep the native source available if prose parsing fails. */ });
  }
  function follow(pane: string, revision: number, offset: number) {
    const source = readSource();
    if (pane !== id || source?.revision !== revision || previous?.revision !== revision ||
        previous.text !== source.text || previous.path !== buffer.file.path) return;
    const link = projection.find(({ from, to }) => offset >= from && offset < to);
    if (!link) return;
    const href = workspaceLinkTarget(link.target, buffer.file.path);
    if (href) openFileLink(href.path, href.line);
  }
  bridge.fileReferenceRequested.connect(follow);
  return { refresh, dispose() { disposed = true; bridge.fileReferenceRequested?.disconnect(follow); } };
}

function attachDesktopSourceColors(bridge: DesktopSourceBridge, id: string, buffer: Buffer,
  readLanguage: () => ReturnType<typeof useSimpleLanguage>, readSource: DesktopSourceReading) {
  if (!bridge.presentSemanticColors) return;
  const present = bridge.presentSemanticColors.bind(bridge);
  let active: { revision: number; text: string; provider: ReturnType<typeof useSimpleLanguage>["client"]; ready: boolean; uri: string } | undefined;
  let stop = () => {};
  let timer: ReturnType<typeof setTimeout> | undefined;
  let ticket = 0;
  function refresh() {
    const source = readSource(), {client: provider, ready, uri} = readLanguage();
    if (source && active?.revision === source.revision && active.text === source.text &&
        active.provider === provider && active.ready === ready && active.uri === uri) return;
    clearTimeout(timer);
    stop();
    stop = () => {};
    active = undefined;
    if (!source) return;
    const next = active = { revision: source.revision, text: source.text, provider, ready, uri };
    present(id, next.revision, []);
    if (!ready || !provider || !sameDocumentUri(uri, documentUri(buffer.file.path))) return;
    const read = () => {
      clearTimeout(timer);
      const request = ++ticket;
      const legend = semanticLegend(provider);
      if (!legend) return;
      const current = () => active === next && readSource()?.revision === next.revision &&
        buffer.text === next.text && readLanguage().client === provider && request === ticket;
      timer = setTimeout(async () => {
        if (!current()) return;
        const data = await provider.semanticTokens(uri).catch(() => null);
        if (current() && data) present(id, next.revision, sourceSemanticColors(next.text, data, legend));
      }, 130);
    };
    stop = provider.onServerCapabilities(read);
    read();
  }
  return { refresh, dispose() { active = undefined; clearTimeout(timer); stop(); } };
}

// Hover carries its own native hit test and ticket. It can retire without
// clearing the completion list or moving the caret to the pointer.
function attachDesktopHover(bridge: DesktopSourceBridge, id: string, buffer: Buffer,
  readLanguage: () => ReturnType<typeof useSimpleLanguage>, readSource: DesktopSourceReading) {
  const { sourceHoverChanged, presentSourceHover } = bridge;
  if (!sourceHoverChanged || !presentSourceHover) return;
  const present = presentSourceHover.bind(bridge);
  let observed: { revision: number; ticket: number; offset: number } | undefined;
  let active: { observation: typeof observed; client: ReturnType<typeof useSimpleLanguage>["client"]; uri: string; ready: boolean } | undefined;
  let closed = false;

  function refresh() {
    const observation = observed;
    const source = readSource();
    const { client, uri, ready } = readLanguage();
    const readable = !!source && source.revision === observation?.revision && ready &&
      sameDocumentUri(uri, documentUri(buffer.file.path));
    if (active && active.observation === observation && active.client === client && active.uri === uri && active.ready === readable) return;
    const previous = active;
    const request = active = { observation, client, uri, ready: readable };
    if (!observation || observation.offset < 0) return;
    const { offset, revision, ticket } = observation;
    if (previous?.observation === observation) present(id, revision, ticket, "");
    if (!source || !readable || !client?.serverCapabilities?.hoverProvider || offset > source.text.length ||
      beforeSplitScalar(source.text, offset) !== offset || (source.text[offset - 1] === "\r" && source.text[offset] === "\n")) return;
    const file = buffer.file, namespace = buffer.namespace;
    void client.hover(uri, utf16ToPosition(source.text, offset)).then(result => {
      const current = readSource(), language = readLanguage();
      if (closed || active !== request || current?.revision !== revision || current.text !== source.text ||
        buffer.file !== file || buffer.namespace !== namespace || language.client !== client || language.uri !== uri || !language.ready) return;
      const text = hoverText(result?.contents).trim().slice(0, 8192);
      if (text) present(id, revision, ticket, text);
    }).catch(() => {});
  }
  const changed = (pane: string, revision: number, ticket: number, offset: number) => {
    if (pane !== id || closed || !Number.isSafeInteger(revision) || !Number.isSafeInteger(ticket) ||
      !Number.isSafeInteger(offset) || ticket <= (observed?.ticket ?? -1)) return;
    observed = { revision, ticket, offset };
    refresh();
  };
  sourceHoverChanged.connect(changed);
  return { refresh, dispose() { closed = true; sourceHoverChanged.disconnect(changed); } };
}

function attachDesktopCaretLanguage(
  bridge: DesktopSourceBridge, id: string, buffer: Buffer,
  readLanguage: () => ReturnType<typeof useSimpleLanguage>,
  readSource: DesktopSourceReading,
) {
  const { caretLanguageChanged, caretCompletionChosen, presentCaretLanguage, applyCaretCompletion } = bridge;
  if (!caretLanguageChanged || !caretCompletionChosen || !presentCaretLanguage || !applyCaretCompletion) return;
  const present = presentCaretLanguage.bind(bridge);
  const apply = applyCaretCompletion.bind(bridge);
  let disposed = false;
  let observed: { revision: number; sequence: number; caret: number; reason: string; typed: string } | undefined;
  let active: { observation: typeof observed; provider: unknown; ready: boolean; writable: boolean; revision?: number } | undefined;
  let choose: ((index: number, insert: boolean) => void) | undefined;
  let inspect: ((index: number) => void) | undefined;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let delimiterTimer: ReturnType<typeof setTimeout> | undefined;
  const structureOwner = {};

  function refresh() {
    const observation = observed;
    const source = readSource(), language = readLanguage(), provider = language.client;
    const ready = !!source && !!provider && language.ready && sameDocumentUri(language.uri, documentUri(buffer.file.path));
    const writable = source?.writable === true;
    if (active && active.observation === observation && active.provider === provider &&
      active.ready === ready && active.writable === writable && active.revision === source?.revision) return;
    const ticket = { observation, provider, ready, writable, revision: source?.revision };
    active = ticket;
    clearTimeout(timer);
    clearTimeout(delimiterTimer);
    choose = undefined;
    inspect = undefined;
    if (!observation || !source || source.revision !== observation.revision) return;
    const { revision, sequence, caret, reason, typed } = observation;
    // A native linked selection can refresh a signature or request an
    // explicit completion. The host retains its field and selection proof.
    const linked = reason === "linked" || reason === "linkedExplicit";
    const navigation = semanticQueries.find(query => reason === "navigation:" + query.kind);
    present(id, revision, sequence, JSON.stringify({ rows: [], ...(!linked ? { occurrences: [], delimiters: [] } : {}),
      ...(navigation ? { navigation: true, hint: { label: ready ? "Searching…" : "Language services are still opening." } } : {}),
    }));
    if (caret < 0 || caret > source.text.length || reason === "dismiss" ||
      beforeSplitScalar(source.text, caret) !== caret || (source.text[caret - 1] === "\r" && source.text[caret] === "\n")) return;
    const { text } = source;
    const { uri } = language;
    const { file, namespace, sourceRevision } = buffer;
    const currentSource = () => !disposed && active === ticket && readSource()?.revision === revision &&
      buffer.file === file && buffer.namespace === namespace && buffer.sourceRevision === sourceRevision &&
      buffer.text === text;
    if (!linked && /[()[\]{}]/.test(text.slice(Math.max(0, caret - 1), caret + 1))) {
      const readDelimiter = (attempt: number) => {
        if (!currentSource()) return;
        const parsed = readEditorStructure(structureOwner, text, file.path, caret + 10_001);
        if (!parsed) {
          if (parsed === null && attempt < 5) delimiterTimer = setTimeout(() => readDelimiter(attempt + 1), 35);
          return;
        }
        const match = sourceDelimiterMatch(parsed, caret, text.length);
        const delimiters = [match?.start, match?.end].flatMap(range => range
          ? [[range.from, range.to, match?.matched ? 1 : 2]] : []);
        if (delimiters.length) present(id, revision, sequence, JSON.stringify({ delimiters }));
      };
      delimiterTimer = setTimeout(() => readDelimiter(0), 0);
    }
    if (!ready || !provider) return;
    const current = () => currentSource() && readLanguage().client === provider && readLanguage().uri === uri && readLanguage().ready;
    const linkedContext = reason === "linkedExplicit" ? desktopLinkedContext(typed, text, caret) : undefined;
    let word = sourceIdentifierPrefix(text, caret);
    if (linkedContext) {
      const collapsed = linkedContext.from === linkedContext.to;
      const from = collapsed ? Math.max(linkedContext.fieldFrom, word?.from ?? caret) : linkedContext.from;
      word = { from, text: collapsed ? text.slice(from, caret) : "" };
    }
    const trigger = reason === "typed" ? providerCompletionTrigger(provider, typed) : undefined;
    const shouldComplete = writable && (reason === "explicit" || !!linkedContext || reason === "typed" && (!!word?.text || !!trigger));
    const position = utf16ToPosition(text, caret);
    if (navigation) {
      const show = (rows: {label: string; detail: string; info: string}[], message: string) => {
        if (current()) present(id, revision, sequence, JSON.stringify({ rows, navigation: true, hint: { label: message } }));
      };
      void querySemanticLocations(provider, uri, position, navigation.kind, typed, current).then(locations => {
        if (!current()) return;
        const targets = locations.flatMap(location => {
          const path = semanticPath(location.uri);
          return path ? [{path, location}] : [];
        });
        const visible = targets.slice(0, 160);
        const lines = text.split("\n");
        choose = index => {
          const entry = visible[index];
          if (!entry || !current()) return;
          const {path, location} = entry;
          openProviderLocation(path, location.range.start.line + 1, location.range.start.character, current,
            semanticLocationName(location));
        };
        show(visible.map(({path, location}) => {
          const {line, character} = location.range.start;
          return {
            label: (location.name ?? path).slice(0, 512),
            detail: `${location.name ? path + ":" : ""}${line + 1}:${character + 1}`.slice(0, 512),
            info: path === file.path ? lines.slice(Math.max(0, line - 1), line + 2).join("\n").slice(0, 4096) : "",
          };
        }), visible.length ? `${navigation.label} · ${visible.length}${visible.length < targets.length ? " shown" : ""}`
          : "No workspace locations found.");
      }).catch(() => show([], "The language service could not find locations. Try again."));
      return;
    }
    let rows: { label: string; detail: string; info: string }[] = [];
    let hint: { label: string; active?: [number, number] } | undefined;
    let commits: { index: number; plans: Record<string, ReturnType<typeof planDesktopCompletion>> } | undefined;
    const publish = () => { if (current()) present(id, revision, sequence, JSON.stringify({ rows, hint, commits })); };
    const workspaceCanResolve = provider.serverCapabilities?.completionProvider?.resolveProvider === true;
    const resolve = async (item: CompletionItem) =>
      await provider.request("completionItem/resolve", { ...item, textDocument: { uri } }) as CompletionItem;
    const row = (item: CompletionItem, label = item.label) => {
      const { detail, info } = completionPresentation(item);
      return { label: (completionKindMark(item.kind) + " " + (label === item.label ? completionPresentation(item).displayLabel : label)).slice(0, 512), detail: detail.slice(0, 512), info: info.slice(0, 4096), kind: item.kind };
    };

    function prepareCommitCharacters(index: number, item: CompletionItem, from: number) {
      if (!Array.isArray(item.commitCharacters) || !readSource()?.writable) return;
      let expansion: ReturnType<typeof completionExpansion>;
      try { expansion = completionExpansion(item); }
      catch { return; }
      const plans: Record<string, ReturnType<typeof planDesktopCompletion>> = {};
      // Leave room in the popup message for the completion labels and documentation.
      let remaining = 65_536;
      for (const character of new Set(item.commitCharacters)) {
        if (typeof character !== "string" || character.length !== 1 || !/^[\p{P}\p{S}]$/u.test(character)) continue;
        try {
          const plan = planDesktopCompletion(uri, file.path, item, { text, writable: true }, from, caret, expansion, true, character);
          remaining -= JSON.stringify(plan).length + 8;
          if (remaining < 0) break;
          plans[character] = plan;
        } catch { /* The native key continues as literal input for an invalid plan. */ }
      }
      if (Object.keys(plans).length) commits = { index, plans };
    }

    async function readCompletions(from: number, prefix: string) {
      const context = trigger ? { triggerKind: 2 as const, triggerCharacter: trigger } : { triggerKind: 1 as const };
      const request = () => provider!.completion(uri, position, context, supportedSnippetTransformPrograms).catch(() => []);
      let offered = await request();
      if (!current()) return;
      if (!offered.length && (trigger || reason === "explicit" || linkedContext)) {
        await new Promise(resolve => setTimeout(resolve, 180));
        if (!current()) return;
        offered = await request();
      }
      if (!current()) return;
      const choices = offered.filter(item => typeof item?.label === "string" && providerCompletionMatches(item, prefix, position)).slice(0, 160);
      rows = choices.map(item => row(item));
      const inspected = new Map<number, Promise<CompletionItem | undefined>>();
      let selected = -1;
      inspect = index => {
        const item = choices[index];
        if (!item || selected === index || !current()) return;
        selected = index;
        if (commits) { commits = undefined; publish(); }
        let preview = inspected.get(index);
        if (!preview) {
          const canResolve = completionResolutionCapability(item) ?? workspaceCanResolve;
          preview = canResolve ? resolve(item).catch(() => undefined) : Promise.resolve(item);
          inspected.set(index, preview);
        }
        void preview.then(details => {
          if (details?.label !== item.label || !current() || selected !== index || !rows[index]) return;
          const resolved = { ...item, ...details };
          rows[index] = row(resolved, item.label);
          if (linkedContext) { publish(); return; }
          if (resolved.insertTextFormat === 2 && Array.isArray(resolved.commitCharacters) && resolved.commitCharacters.length) {
            // Resolve in advance for a native key, without reading the user's
            // clipboard. A snippet that needs it remains an explicit choice.
            const stillSelected = () => current() && selected === index;
            void resolveSnippetCompletion(resolved, {
              source: text, from: caret, to: caret, current: stillSelected, request: resolve,
              clipboard: async () => { throw Error("Commit punctuation needs a snippet without clipboard context."); },
            }).then(prepared => {
              if (!stillSelected()) return;
              prepareCommitCharacters(index, prepared, from);
              publish();
            }).catch(() => { /* The key remains ordinary native input. */ });
          } else prepareCommitCharacters(index, resolved, from);
          publish();
        });
      };
      choose = (index, insert) => {
        const item = choices[index];
        if (!item || !current() || !readSource()?.writable) return;
        selected = -1;
        choose = undefined;
        inspect = undefined;
        commits = undefined;
        rows = [];
        publish();
        void accept(item, from, insert);
      };
      publish();
      inspect(0);
    }

    async function accept(item: CompletionItem, from: number, insert: boolean) {
      try {
        const resolved = await resolveSnippetCompletion(item, {
          source: text, from: linkedContext?.from ?? caret, to: linkedContext?.to ?? caret, current,
          request: resolve,
        });
        if (!current() || !readSource()?.writable) return;
        const expansion = completionExpansion(resolved);
        const draft = linkedContext
          ? planDesktopLinkedCompletion(uri, file.path, resolved, { text, writable: true }, from, linkedContext, expansion, insert)
          : planDesktopCompletion(uri, file.path, resolved, { text, writable: true }, from, caret, expansion, insert);
        const payload = draft.fields ? { edits: draft.edits, fields: draft.fields,
          ...("linked" in draft ? { linked: draft.linked } : {}) } : draft.edits;
        apply(id, revision, sequence, JSON.stringify(payload), draft.caret, accepted => {
          if (!accepted && current()) buffer.setCompletionNotice("The source or caret changed. Request completions again.");
        });
      } catch (error) {
        if (current()) buffer.setCompletionNotice(error instanceof Error ? error.message : String(error));
      }
    }

    timer = setTimeout(() => {
      if (!current()) return;
      if (!linked) void provider.documentHighlight(uri, position).catch(() => []).then(highlights => {
        if (current()) present(id, revision, sequence, JSON.stringify({ occurrences: sourceOccurrences(text, highlights) }));
      });
      void provider.signatureHelp(uri, position).catch(() => null).then(help => {
        if (!help || !current()) return;
        const label = signatureLabel(help);
        if (label && label.length <= 4096) { hint = { label, active: activeParameter(help) }; publish(); }
      });
      if (shouldComplete && word) void readCompletions(word.from, word.text);
    }, reason === "explicit" || linkedContext ? 0 : 75);
  }

  const changed = (pane: string, revision: number, sequence: number, caret: number, reason: string, typed: string) => {
    if (pane === id && reason === "quickFix") {
      const source = readSource(), language = readLanguage(), selection = captureRustSourceSelection(buffer);
      const {client, uri, ready, diagnostics, diagnosticSource} = language;
      if (source?.revision !== revision || !source.writable || !selection || selection.head !== caret ||
          !ready || !client?.serverCapabilities?.codeActionProvider || !sameDocumentUri(uri, documentUri(buffer.file.path))) return;
      const diagnostic = sourceDiagnosticAt(source.text, diagnostics, diagnosticSource, caret);
      if (!diagnostic) { buffer.setCompletionNotice("Place the caret on a current diagnostic to open Quick Fix."); return; }
      const current = () => selection.current() && readSource()?.revision === revision && readSource()?.writable === true &&
        readLanguage().client === client && readLanguage().uri === uri && readLanguage().ready &&
        readLanguage().diagnostics.includes(diagnostic);
      requestContextualAction({ buffer, diagnostic, range: diagnostic.range, current });
      return;
    }
    if (pane !== id || disposed || !Number.isSafeInteger(sequence) || sequence <= (observed?.sequence ?? -1) ||
      !Number.isSafeInteger(revision) || !Number.isSafeInteger(caret)) return;
    observed = { revision, sequence, caret, reason, typed };
    refresh();
  };
  const picked = (pane: string, revision: number, sequence: number, index: number, insert: boolean) => {
    if (pane === id && observed?.revision === revision && observed.sequence === sequence) choose?.(index, insert);
  };
  const selected = (pane: string, revision: number, sequence: number, index: number) => {
    if (pane === id && observed?.revision === revision && observed.sequence === sequence) inspect?.(index);
  };
  caretLanguageChanged.connect(changed);
  bridge.caretCompletionSelected?.connect(selected);
  caretCompletionChosen.connect(picked);
  return { refresh, dispose() {
    disposed = true;
    clearTimeout(timer);
    clearTimeout(delimiterTimer);
    caretLanguageChanged.disconnect(changed);
    bridge.caretCompletionSelected?.disconnect(selected);
    caretCompletionChosen.disconnect(picked);
  } };
}
</ui:copy>

<ui:file path="apps/web/src/simple/Document.tsx"><ui:paste select="#simple-browser-semantic-locations"/><ui:paste select="#simple-browser-rust-source"/><ui:paste select="#simple-browser-rust-caret-language"/><ui:paste select="#simple-browser-rust-link-fields"/><ui:paste select="#simple-browser-rust-provider-offers"/><ui:paste select="#simple-browser-rust-completion-input"/><ui:paste select="#simple-browser-rust-inline-language"/><ui:paste select="#simple-browser-rust-delimiters"/><ui:paste select="#simple-browser-rust-document-body"/><ui:paste select="#simple-browser-rust-find"/><ui:paste select="#simple-1a4a59fc95-0"/><ui:paste select="#simple-document-minimap"/><ui:paste select="#simple-desktop-caret-language"/></ui:file>

<ui:file path="apps/web/src/simple/DesktopSourceSelection.ts"><ui:paste select="#simple-desktop-source-selection"/></ui:file>
<ui:file path="apps/web/src/simple/DesktopSourceSelection.test.ts"><ui:paste select="#simple-desktop-source-selection-test"/></ui:file>

</ui:doc>
