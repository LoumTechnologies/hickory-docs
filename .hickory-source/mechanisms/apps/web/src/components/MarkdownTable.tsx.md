<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/components/MarkdownTable.tsx

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.


<a id="output-04adf2e0e8b7"></a>
## `apps/web/src/components/MarkdownTable.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Cell formatting keeps numbers numeric](../../../../../guarantees/authoring/cell-formatting-keeps-numbers-numeric/contract.md), [Markdown tables use the table editor](../../../../../guarantees/authoring/markdown-tables-use-the-table-editor/contract.md).

<a id="f-04adf2e0e8b7-MarkdownTable"></a>
### `MarkdownTable`

The native bundle mounts this same Markdown/CSV adapter, rather than maintaining another spreadsheet implementation. Each edit names an exact host revision and waits for a new authoritative snapshot before another write. Layout remains local. Formula RPC is limited to language discovery, evaluation and tracing; its bounded requests never grant the local page general network access. Host source changes update the existing React grid so selection and size survive accepted edits. A native rejection refreshes the snapshot and never reports a save.

Initially fill the native editor’s already reserved rectangle instead of shrinking the document when the richer capability arrives. Once the user explicitly changes viewport height, let that chosen scroller height determine the native anchor. Row insertion and column sizing do not silently contract the original viewport.

The native table measures its intrinsic grid and toolbar height. Never stretch the measurement root to the WebView height: that would measure the last assigned slot rather than content and keep small tables permanently tall.

<storycode:copy id="f-04adf2e0e8b7-MarkdownTable">
import { NotebookOutputs } from "./NotebookOutputs";
import { notebookOutputs } from "../lib/notebookOutput";
import { Component, useMemo, useState, type ReactNode } from "react";
import { createRoot } from "react-dom/client";
import { TablePanel, type TableLayout, type TablePanelProps } from "./TablePanel";
import { parseCsv, writeCsv } from "../lib/csv";
import { splitFormatComment, withFormatComment } from "../lib/tableFormats";
import { markdownRows, writeMarkdownTable } from "../lib/markdownTable";
import { findLinks, inlineCodePattern } from "../lib/mdLinks";
import { workspaceLinkTarget } from "../lib/revealLine";

export type TableLinkResolver = (href: string) => (() => void) | undefined;

function linkedCell(text: string, linkFor: TableLinkResolver): ReactNode {
  const code = [...text.matchAll(inlineCodePattern())];
  const parts: ReactNode[] = [];
  let end = 0;
  for (const link of findLinks(text)) {
    if (link.image || code.some(span => link.from < span.index! + span[0].length && link.to > span.index!)) continue;
    const open = linkFor(link.target);
    if (!open) continue;
    parts.push(text.slice(end, link.from), <button
      key={link.from} type="button" className="table-panel__link"
      onPointerDown={event => event.stopPropagation()}
      onMouseDown={event => event.stopPropagation()}
      onKeyDown={event => event.stopPropagation()}
      onDoubleClick={event => event.stopPropagation()}
      onClick={event => { event.stopPropagation(); open(); }}
    >{link.text}</button>);
    end = link.to;
  }
  return parts.length ? [...parts, text.slice(end)] : text;
}

/** The existing spreadsheet surface, backed by Markdown rather than CSV. */
export function MarkdownTable({ source, onChange, linkFor, ...props }: TablePanelProps & { linkFor?: TableLinkResolver }) {
  const { body, formats } = splitFormatComment(source);
  const csv = writeCsv({ rows: markdownRows(body), delimiter: ",", newline: "\n", trailingNewline: false });
  return <TablePanel fitProseDefault {...props} source={csv} formats={formats} delimiter="," header
    renderCellText={linkFor ? value => linkedCell(value, linkFor) : undefined}
    onChange={onChange ? (next, formats = "", actor) => { const text = withFormatComment(writeMarkdownTable(body, parseCsv(next, ",").rows), formats); if (actor) onChange(text, undefined, actor); else onChange(text); } : undefined} />;
}

export interface NativeTableSnapshot {
  revision: string; source: string; format: "csv" | "markdown"; readonly: boolean;
  documentPath?: string;
  delimiter?: string; language?: string; header?: boolean;
  scope?: import("../api/types").FormulaScope;
  calculationRevision?: string;
  hasFormulaEngine?: boolean;
  externalRowGutter?: boolean;
  reserveControlSpace?: boolean;
  documentControls?: boolean;
  writeAllowed?: boolean;
}
type NativeTableMessage = { kind: string; revision?: string; [key: string]: unknown };
/** The native page has no network capability. Only formula RPC and guarded edits leave it. */
export function mountNativeTable(host: HTMLElement, post: (message: NativeTableMessage) => void) {
  host.classList.remove("native-table-fill");
  let current: NativeTableSnapshot | null = null, writing = false, serial = 0;
  const pending = new Map<number, { resolve: (value: unknown) => void; reject: (error: Error) => void; timer: ReturnType<typeof setTimeout> }>();
  const rpc = <T,>(operation: string, language?: string, rows?: string[][]): Promise<T> => new Promise((resolve, reject) => {
    const id = ++serial;
    const timer = setTimeout(() => { pending.delete(id); reject(Error("Formula request timed out. Check the workspace connection and retry.")); }, 30000);
    pending.set(id, { resolve: value => resolve(value as T), reject, timer });
    post({ kind: "formula", id, operation, language, rows, scope: current?.scope });
  });
  const formulaApi: NonNullable<TablePanelProps["formulaApi"]> = {
    formulaLanguages: () => rpc("languages"), evaluateFormulas: (language, rows) => rpc("evaluate", language, rows), traceFormulas: (language, rows) => rpc("trace", language, rows),
  };
  function Surface({ snapshot }: { snapshot: NativeTableSnapshot }) {
    // Retry on engine attachment, scope changes and new recorded outputs.
    const scopedApi = useMemo(() => ({ ...formulaApi }), [
      snapshot.scope?.source, snapshot.scope?.table, snapshot.scope?.document,
      snapshot.calculationRevision, snapshot.hasFormulaEngine,
    ]);
    const [layout, setLayout] = useState<TableLayout>({});
    const Panel = snapshot.format === "markdown" ? MarkdownTable : TablePanel;
    const documentPath = snapshot.documentPath;
    return <Panel embeddedControls={snapshot.documentControls ? "document" : snapshot.reserveControlSpace === false ? "overlay" : "bounded"} readOnlyMessage={null} source={snapshot.source} delimiter={snapshot.delimiter} language={snapshot.language} header={snapshot.header} chooseFormulaLanguage formulaApi={scopedApi}
      linkFor={documentPath ? (href: string) => {
        if (!workspaceLinkTarget(href, documentPath)) return undefined;
        return () => {
          if (current === snapshot && !writing) post({ kind: "link", revision: snapshot.revision, href });
        };
      } : undefined}
      sourceIdentity="native-inline-table" sourceCurrent={() => current === snapshot && !writing && !snapshot.readonly && snapshot.writeAllowed !== false}
      layout={layout} onLayout={next => { if (next.height !== undefined) host.classList.remove("native-table-fill"); setLayout(next); }}
      onChange={snapshot.readonly ? undefined : source => {
        if (current !== snapshot || writing || snapshot.writeAllowed === false) return;
        writing = true;
        post({ kind: "change", revision: snapshot.revision, source });
      }} />;
  }
  class Boundary extends Component<{ children: ReactNode }, { failed: boolean }> {
    state = { failed: false };
    static getDerivedStateFromError() { return { failed: true }; }
    componentDidCatch() { post({ kind: "unavailable" }); }
    render() { return this.state.failed ? null : this.props.children; }
  }
  const root = createRoot(host);
  let lastHeight = 0;
  let rowsPending = false;
  let lastGutter = "";
  let lastControlVisibility = "";
  let windowBlurred = false;
  type ControlLine = { offset: number; height: number };
  type Placement = { leading: number; before: ControlLine | null; after: ControlLine | null };
  // Measure in WebView viewport coordinates. The sticky letter header clips
  // scrolled rows, and a partly clipped row keeps its original label center.
  const reportRows = () => {
    rowsPending = false;
    const snapshot = current;
    if (!snapshot?.externalRowGutter) return;
    if (snapshot.documentControls) {
      // The native gutter can focus the grid programmatically. Use the DOM
      // focus owner to keep paint and the native hit areas in sync.
      host.toggleAttribute("data-table-focused", !windowBlurred && host.contains(document.activeElement));
      const visible = (edge: string) => {
        const strip = host.querySelector(`[data-block-control-edge="${edge}"]`);
        return !!strip && getComputedStyle(strip).visibility === "visible";
      };
      const controls = { kind: "controls", revision: snapshot.revision, before: visible("before"), after: visible("after") };
      const key = JSON.stringify(controls);
      if (key !== lastControlVisibility) { lastControlVisibility = key; post(controls); }
    }
    const grid = host.querySelector<HTMLTableElement>(".table-panel__grid");
    const scroll = grid?.closest(".table-panel__scroll");
    const body = grid?.tBodies[0];
    const head = grid?.querySelector(".table-panel__head")?.getBoundingClientRect();
    if (!scroll || !body || !head) return;
    const viewport = scroll.getBoundingClientRect();
    const origin = snapshot.documentControls
      ? scroll.closest(".table-panel__grid-anchor")?.getBoundingClientRect().top ?? 0 : 0;
    const bottom = Math.max(0, Math.min(window.innerHeight, viewport.bottom));
    const top = Math.min(bottom, Math.max(0, viewport.top, head.bottom));
    // Only visit visible rows even when the grid holds thousands of records.
    let lo = 0, hi = body.rows.length;
    while (lo < hi) {
      const mid = (lo + hi) >>> 1;
      if (body.rows[mid].getBoundingClientRect().bottom <= top) lo = mid + 1;
      else hi = mid;
    }
    const rows: number[][] = [];
    for (let i = lo; i < body.rows.length && rows.length < 256; i++) {
      const row = body.rows[i], rect = row.getBoundingClientRect();
      if (rect.top >= bottom) break;
      rows.push([i + 1, rect.top - origin, rect.height, row.cells[0]?.classList.contains("table-panel__gutter--active") ? 1 : 0]);
    }
    const event = { kind: "row-gutter", revision: snapshot.revision, top: Math.max(0, top - origin), bottom: Math.max(0, bottom - origin), rows };
    const key = JSON.stringify(event);
    if (key !== lastGutter) { lastGutter = key; post(event); }
  };
  const scheduleRows = () => {
    if (!current?.externalRowGutter || rowsPending) return;
    rowsPending = true;
    // A mounted WebView can defer animation frames while the window is
    // inactive. Coalesce DOM mutations without waiting for a paint.
    queueMicrotask(reportRows);
  };
  const changes = new MutationObserver(scheduleRows);
  changes.observe(host, { childList: true, subtree: true, attributes: true, attributeFilter: ["class", "style"] });
  host.addEventListener("focusin", scheduleRows);
  host.addEventListener("focusout", scheduleRows);
  const onWindowFocus = () => { windowBlurred = false; scheduleRows(); };
  const onWindowBlur = () => { windowBlurred = true; scheduleRows(); };
  window.addEventListener("focus", onWindowFocus);
  window.addEventListener("blur", onWindowBlur);
  window.addEventListener("scroll", scheduleRows, true);
  window.addEventListener("resize", scheduleRows);
  const observer = new ResizeObserver(() => {
    scheduleRows();
    // The document may receive its snapshot before React and the local CSS
    // have painted a grid. An empty or unstyled host has no table height.
    const scroll = host.querySelector(".table-panel__scroll");
    if (!scroll || getComputedStyle(scroll).overflowY !== "auto" || !scroll.clientWidth) return;
    const panel = scroll.closest(".table-panel");
    if (!panel) return;
    // The protruding native viewport inset is outside the measured panel.
    const height = Math.max(30, Math.min(1200, Math.ceil(panel.getBoundingClientRect().height)));
    if (current && height !== lastHeight) { lastHeight = height; post({ kind: "height", revision: current.revision, height }); }
  });
  observer.observe(host);
  const bridge = {
    update(snapshot: NativeTableSnapshot) {
      current = snapshot; writing = false;
      host.classList.toggle("native-table-external-rows", snapshot.externalRowGutter === true);
      if (!snapshot.externalRowGutter) lastGutter = "";
      if (!snapshot.documentControls) lastControlVisibility = "";
      const columns = snapshot.format === "markdown"
        ? markdownRows(splitFormatComment(snapshot.source).body).reduce((width, row) => Math.max(width, row.length), 1)
        : 1;
      host.style.setProperty("--native-table-columns", String(columns));
      root.render(<Boundary><Surface snapshot={snapshot} /></Boundary>);
      scheduleRows();
    },
    placeControls(placement: Placement | null) {
      host.classList.toggle("native-table-document-controls", placement !== null);
      host.style.setProperty("--native-table-leading", `${placement?.leading ?? 0}px`);
      for (const edge of ["before", "after"] as const) {
        const line = placement?.[edge];
        host.toggleAttribute(`data-no-${edge}`, !line);
        if (!line) continue;
        host.style.setProperty(`--native-table-${edge}-offset`, `${line.offset}px`);
        host.style.setProperty(`--native-table-${edge}-height`, `${line.height}px`);
      }
      scheduleRows();
    },
    selectRow({ revision, row, extend }: { revision: string; row: number; extend: boolean }) {
      if (!current?.externalRowGutter || current.revision !== revision || writing || !Number.isSafeInteger(row) || row < 1) return;
      const header = host.querySelector<HTMLTableElement>(".table-panel__grid")?.tBodies[0]?.rows[row - 1]
        ?.querySelector(".table-panel__gutter");
      if (!header) return;
      // A gutter button lives outside WebKit. Give focus to the grid as
      // part of selecting its row, as a click inside the grid would.
      host.querySelector<HTMLElement>(".table-panel")?.focus({ preventScroll: true });
      header.dispatchEvent(new MouseEvent("click", { bubbles: true, shiftKey: extend }));
    },
    reply(id: number, value: unknown, error?: string) {
      const request = pending.get(id); if (!request) return;
      pending.delete(id); clearTimeout(request.timer);
      if (error) request.reject(Error(error)); else request.resolve(value);
    },
    dispose() {
      observer.disconnect(); changes.disconnect();
      current = null;
      host.removeEventListener("focusin", scheduleRows);
      host.removeEventListener("focusout", scheduleRows);
      window.removeEventListener("focus", onWindowFocus);
      window.removeEventListener("blur", onWindowBlur);
      window.removeEventListener("scroll", scheduleRows, true);
      window.removeEventListener("resize", scheduleRows);
      root.unmount(); for (const request of pending.values()) { clearTimeout(request.timer); request.reject(Error("Table closed")); } pending.clear(); },
  };
  post({ kind: "ready" });
  return bridge;
}

/** Published outputs have no editing callbacks and never interpret equals-prefixed values. */
export function mountNativeOutput(host: HTMLElement) {
  const root = createRoot(host);
  return { update(source: string) { const value = notebookOutputs(source); root.render(<><NotebookOutputs outputs={value.outputs} />{value.text.trim() && <pre>{value.text}</pre>}</>); }, dispose() { root.unmount(); } };
}
</storycode:copy>

### Assemble `apps/web/src/components/MarkdownTable.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/components/MarkdownTable.tsx"><storycode:paste select="#f-04adf2e0e8b7-MarkdownTable"/></storycode:file>

</storycode:doc>
