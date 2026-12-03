import { useLayoutEffect, useMemo } from "react";
import { api } from "../../api/client";
import type { FormulaScope } from "../../api/types";
import type { TablePanelProps } from "../../components/TablePanel";
import { markdownTableBlocks } from "../../editor/markdownTables";
import { structureOf } from "../../editor/wysiwyg";
import { replaceTable } from "../../editor/tableEdit";
import { MarkdownTable } from "../../components/MarkdownTable";
import type { TableLinkResolver } from "../../components/MarkdownTable";
import { openLocation, workspaceLinkTarget } from "../../lib/revealLine";
import { Engaged } from "../../components/Engaged";
import { TablePanel } from "../../components/TablePanel";
import { tableKey } from "../../lib/uiState";
import type { EditorView } from "@codemirror/view";
import type { RenderedSlot } from "../../editor/rendered";
import type { ElementView } from "../types";

function DocumentTable({ scope, markdown, revision, ...props }: TablePanelProps & { scope?: FormulaScope; markdown: boolean; revision?: string; linkFor?: TableLinkResolver }) {
  const formulaApi = useMemo(() => ({
    formulaLanguages: api.formulaLanguages,
    evaluateFormulas: (language: string, rows: string[][]) => api.evaluateFormulas(language, rows, scope),
    traceFormulas: (language: string, rows: string[][]) => api.traceFormulas(language, rows, scope),
  }), [scope?.source, scope?.table, scope?.document, revision]);
  const Panel = markdown ? MarkdownTable : TablePanel;
  return <Panel {...props} formulaApi={formulaApi} />;
}

// The rendered block starts in the content column. Measure the real
// CodeMirror rail so font changes and wider source line numbers keep the
// table's row labels aligned with the surrounding line numbers.
function InlineTableRail({ slot, view, children }: {
  slot: RenderedSlot; view: EditorView | null;
  children: React.ReactNode;
}) {
  const host = slot.el;
  useLayoutEffect(() => {
    const numbers = view?.dom.querySelector<HTMLElement>(".cm-gutters-before .cm-lineNumbers");
    if (!view || !numbers) return;
    const measure = () => {
      const gutter = numbers.getBoundingClientRect();
      if (!gutter.width) return;
      const offset = host.getBoundingClientRect().left + view.scrollDOM.scrollLeft - gutter.left;
      host.style.setProperty("--table-gutter-offset", `${Math.max(0, offset)}px`);
      host.style.setProperty("--table-row-gutter-width", `${gutter.width}px`);
    };
    const observer = new ResizeObserver(measure);
    observer.observe(numbers);
    observer.observe(view.contentDOM);
    measure();
    return () => {
      observer.disconnect();
      host.style.removeProperty("--table-gutter-offset");
      host.style.removeProperty("--table-row-gutter-width");
    };
  }, [host, view]);
  return <Engaged className="rendered-table">{children}</Engaged>;
}

/** `<hick:table>`: CSV in the document, drawn and edited as a grid. */
export const tableView: ElementView = {
  kind: "table",
  draws: (block) => block.name === "table" || block.name === "markdown-table",
  render(slot, cx) {
    // Named by the table's own `path` where it has one, so the size
    // survives prose being written above it — see `tableKey`.
    const document = cx.view?.state.doc;
    const structure = cx.view ? structureOf(cx.view.state) : null;
    const block = structure && document ? structure.blocks.find(b => b.from === slot.at) ?? markdownTableBlocks(structure, document.toString()).find(b => b.from === slot.at) : null;
    const anchored = !!block && cx.view?.state.doc.sliceString(block.contentFrom, block.contentTo) === slot.text;
    const readingCurrent = () => anchored && !!cx.view?.dom.isConnected && cx.view.state.doc === document;
    const sourceCurrent = () => readingCurrent() && !cx.view?.state.readOnly;
    const key = tableKey(cx.path, slot.index, slot.table?.path);
    return (
      // Behind the engage gate: at rest the wheel scrolls the DOCUMENT
      // through the grid; clicking into the table is what buys its own
      // scrolling (styles.css hides the internal overflow until then).
      <InlineTableRail slot={slot} view={cx.view}>
        <DocumentTable
          markdown={slot.table?.format === "markdown"}
          revision={JSON.stringify(cx.execBlocks ?? [])}
          scope={block?.attrs.id && document ? { source: document.toString(), table: block.attrs.id, document: cx.docId } : undefined}
          chooseFormulaLanguage={cx.simpleTables}
          sourceCurrent={sourceCurrent}
          linkFor={cx.path ? href => {
            const target = workspaceLinkTarget(href, cx.path!);
            if (!target) return undefined;
            return () => { if (readingCurrent()) openLocation(target.path, target.line); };
          } : undefined}
          sourceIdentity={`${cx.path ?? "unnamed document"}#table:${slot.index}@${slot.at}`}
          embeddedControls="adjacent"
          layout={cx.tableLayouts?.[key]}
          onLayout={(size) => cx.onTableLayout?.(key, size)}
          source={slot.table?.format === "markdown" ? slot.text : slot.text.replace(/^\r?\n/, "")}
          header={slot.table?.header ?? true}
          delimiter={slot.table?.delimiter}
          language={slot.table?.language}
          formats={slot.table?.formats ?? ""}
          // An edit in the grid rewrites the CSV in the document, in place.
          // The document stays the source of truth — there is no second
          // copy of the table anywhere — which is what keeps the file a
          // file somebody reviews in a diff.
          onChange={cx.view && !cx.view.state.readOnly ? (csv, formats = "", actor) => slot.table?.format === "markdown"
            ? cx.replaceBlockContent(slot, csv, actor?.kind === "agent" ? "input.uiAgentTable" : "input.table") : replaceTable(slot, cx, csv, formats, actor?.kind === "agent") : undefined}
        />
      </InlineTableRail>
    );
  },
};
