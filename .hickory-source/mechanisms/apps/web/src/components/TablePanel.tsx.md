<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/components/TablePanel.tsx

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-38d5395d7736"></a>
## `apps/web/src/components/TablePanel.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [A fill handle extends formulas](../../../../../guarantees/authoring/a-fill-handle-extends-formulas/contract.md), [A Table Is A Dataset And A Paragraph](../../../../../guarantees/authoring/a-table-is-a-dataset-and-a-paragraph/contract.md), [Cell formatting keeps numbers numeric](../../../../../guarantees/authoring/cell-formatting-keeps-numbers-numeric/contract.md), [A Formula Is An Expression In A Real Language](../../../../../guarantees/execution/a-formula-is-an-expression-in-a-real-language/contract.md), [Stepping A Table Replays The Order The Host Chose](../../../../../guarantees/execution/stepping-a-table-replays-the-order-the-host-chose/contract.md).

<a id="f-38d5395d7736-TableLayout"></a>
### `TableLayout`

<storycode:copy id="f-38d5395d7736-TableLayout">
import { useTableGestureActions, type TableClipboard } from "./useTableGestureActions";
import { SelectAll, Resizer, HeightResizer } from "./TableGridControls";
import { useCallback, useEffect, useId, useMemo, useRef, useState } from "react";

import { useUiCommands, useUiRevision } from "../lib/uiActionBridge";
import type { UiActor, UiCommand, UiOutcome } from "../lib/uiActions";
import { fillExtent, fillTable } from "../lib/tableFill";
import { currencyInput, displayNumber, readFormats, writeFormats } from "../lib/tableFormats";
import { TableFormatControl } from "./TableFormatControl";
import { TableFillHandle } from "./TableFillHandle";
import { useTableFill } from "./useTableFill";
import { api } from "../api/client";
import type { FormulaStep } from "../api/types";
import {
  cellLabel,
  columnLabel,
  isFormula,
  parseCellLabel,
} from "../lib/cellRef";
import { pointAt, type PointedAt } from "../lib/formulaPoint";
import { moveFormulaReferences } from "../lib/formulaReferences";
import { columnsPhrase, rowsPhrase, tableMenuItems } from "../lib/tableMenu";
import {
  parseClipboardTable,
  toHtmlTable,
  toTabSeparated,
} from "../lib/tableClipboard";
import {
  allSelection,
  cellSelection,
  cellsIn,
  columnSelection,
  columnsIn,
  containsCell,
  extendTo,
  isSingleCell,
  rowSelection,
  rowsIn,
  selectionLabel,
  type Cell as CellAt,
  type Selection,
} from "../lib/tableSelection";

import { fittedRows, intrinsic } from "../lib/tableFit";

import { ContextMenu } from "./ContextMenu";
import { FormulaDebugger } from "./FormulaDebugger";
import { TableSizeDialog } from "./TableSizeDialog";
import { TableCell, tableCaretOffset, tableTextMeasure } from "./TableCell";
import { UiCheckbox } from "./UiCheckbox";
import { FeatureSettings } from "./FeatureSettings";
import { useTableLayout } from "./useTableLayout";

import {
  cellAt,
  clearCells,
  columnCount,
  filledSize,
  insertColumnWithFormulaReferences,
  insertColumn,
  insertRowWithFormulaReferences,
  insertRow,
  parseCsv,
  pasteBlock,
  removeColumns,
  removeRows,
  resizeTable,
  withCell,
  writeCsv,
  type Csv,
} from "../lib/csv";

/**
 * How big a table was left, per table.
 *
 * Presentation, so it is NOT written into the CSV: the file is a dataset a
 * script reads, and a column width is not something it has an opinion about.
 * It lives in the workspace's own state, keyed by the table's `path` when it
 * has one — see lib/uiState.ts.
 */
export interface TableLayout {
  /** Wrap and distribute columns inside the document's prose measure. */
  fitProse?: boolean;
  /** The grid's visible height in pixels. Absent means the default measure. */
  height?: number;
  /** Column widths in pixels, keyed by column index. */
  widths?: Record<string, number>;
  /** Row heights in pixels, keyed by row index. Absent rows are the default
   * measure, which is what nearly every row is. */
  heights?: Record<string, number>;
}

</storycode:copy>
Only a supplied edit callback exposes spreadsheet mutation controls. A live
source guard checks writes again after asynchronous work. An embedding panel
can explain its own read-only state while sharing the same grid.


<a id="f-38d5395d7736-TablePanelProps"></a>
### `TablePanelProps`

<storycode:copy id="f-38d5395d7736-TablePanelProps">
export interface TablePanelProps {
  /** The CSV source, exactly as it sits in the document. */
  source: string;
  /** Whether the first row names the columns. */
  header?: boolean;
  /** Forced delimiter; guessed from the text when absent. */
  delimiter?: string;
  /** The new CSV text after an edit. Absent means read-only — a generated
   * table has a document behind it, and editing the output is not the way. */
  onChange?: (csv: string, formats?: string, actor?: UiActor) => void;
  /** Embedder message for a read-only grid, or null when the containing panel explains it. */
  readOnlyMessage?: string | null;
  /** Live owning-editor guard; a view refresh alone cannot authorize a stale source write. */
  sourceCurrent?: () => boolean;
  sourceIdentity?: string;
  /** Present only when the document can persist number formats. */
  formats?: string;
  /** The language this table's formulas are written in. Absent means the
   * table has no formulas: a cell beginning with `=` is then just text, which
   * is what it was before formulas existed and what a table of shell snippets
   * still needs it to be. */
  language?: string;
  /** Explicit opt-in for plain CSV/Markdown; the choice lasts for this grid session. */
  chooseFormulaLanguage?: boolean;
  /** Native hosts forward only formula requests to the same workspace backend. */
  formulaApi?: Pick<typeof api, "evaluateFormulas" | "traceFormulas" | "formulaLanguages">;
  /** How big this table was left last time. Seeded once — the panel owns it
   * from then on and reports changes through `onLayout`. */
  layout?: TableLayout;
  /** Remember a new size. Absent means the size is this session's only. */
  onLayout?: (next: TableLayout) => void;
  /** Row numbers alongside both the first column and the document rail. */
  laneRight?: boolean;
  /** Presentation bounds for a grid mounted in another editing surface. */
  embeddedControls?: "adjacent" | "bounded" | "overlay" | "document";
  /** Markdown tables default to fitting the prose measure; CSV does not. */
  fitProseDefault?: boolean;
  renderCellText?: (value: string) => React.ReactNode;
}

</storycode:copy>
<a id="f-38d5395d7736-times"></a>
### `times`

Apply `step` to the table `n` times (at least once).
Inserting three rows is inserting one row three times at the same index —
which is also how a spreadsheet reads "select three rows, insert". Kept out
of the component because it is arithmetic, not state.

<storycode:copy id="f-38d5395d7736-times">
/** Apply `step` to the table `n` times (at least once).
 *
 * Inserting three rows is inserting one row three times at the same index —
 * which is also how a spreadsheet reads "select three rows, insert". Kept out
 * of the component because it is arithmetic, not state. */
function times(table: Csv, n: number, step: (t: Csv) => Csv): Csv {
  let out = table;
  for (let i = 0; i < Math.max(1, n); i++) out = step(out);
  return out;
}

</storycode:copy>
<a id="f-38d5395d7736-MIN_COLUMN_WIDTH"></a>
### `MIN_COLUMN_WIDTH`

Narrow enough to tuck a column out of the way, wide enough to grab again.

<storycode:copy id="f-38d5395d7736-MIN_COLUMN_WIDTH">
/** Narrow enough to tuck a column out of the way, wide enough to grab again. */
const MIN_COLUMN_WIDTH = 40;
</storycode:copy>
<a id="f-38d5395d7736-MIN_ROW_HEIGHT"></a>
### `MIN_ROW_HEIGHT`

Short enough to squeeze a row down to a line, tall enough to grab again.

<storycode:copy id="f-38d5395d7736-MIN_ROW_HEIGHT">
/** Short enough to squeeze a row down to a line, tall enough to grab again. */
const MIN_ROW_HEIGHT = 16;
</storycode:copy>
<a id="f-38d5395d7736-MAX_COLUMN_WIDTH"></a>
### `MAX_COLUMN_WIDTH`

The ceilings, matching what `readTableLayout` will store: a fit is driven
by content, and one enormous cell must not make a column nobody can scroll
past.

<storycode:copy id="f-38d5395d7736-MAX_COLUMN_WIDTH">
/** The ceilings, matching what `readTableLayout` will store: a fit is driven
 * by content, and one enormous cell must not make a column nobody can scroll
 * past. */
const MAX_COLUMN_WIDTH = 2000;
</storycode:copy>
<a id="f-38d5395d7736-FIT_BORDER"></a>
### `FIT_BORDER`

The slack on a fit, which is not the same on both axes.
One pixel is the cell's own border, which the measurement does not include
and the declared size does.
A WIDTH gets one more, because rounding a fractional measurement up can
still land on the text and a column set to precisely its content clips the
last letter into an ellipsis — measured in a browser: text whose
`scrollWidth` reports 229 has an intrinsic width of 230. A height has no
ellipsis to fall foul of, and the extra pixel there would be worse than
useless: one line of this font measures 23, so a border and nothing else
puts a fitted row at exactly the 24 it started at, and double-clicking a
row that already fits leaves it alone.

<storycode:copy id="f-38d5395d7736-FIT_BORDER">
/**
 * The slack on a fit, which is not the same on both axes.
 *
 * One pixel is the cell's own border, which the measurement does not include
 * and the declared size does.
 *
 * A WIDTH gets one more, because rounding a fractional measurement up can
 * still land on the text and a column set to precisely its content clips the
 * last letter into an ellipsis — measured in a browser: text whose
 * `scrollWidth` reports 229 has an intrinsic width of 230. A height has no
 * ellipsis to fall foul of, and the extra pixel there would be worse than
 * useless: one line of this font measures 23, so a border and nothing else
 * puts a fitted row at exactly the 24 it started at, and double-clicking a
 * row that already fits leaves it alone.
 */
const FIT_BORDER = 1;
</storycode:copy>
<a id="f-38d5395d7736-FIT_ANTI_CLIP"></a>
### `FIT_ANTI_CLIP`

<storycode:copy id="f-38d5395d7736-FIT_ANTI_CLIP">
const FIT_ANTI_CLIP = 1;
</storycode:copy>
<a id="f-38d5395d7736-ROW_HEIGHT"></a>
### `ROW_HEIGHT`

How far the pointer has to travel before a press on a grid line is a DRAG
rather than a click.
This is what stops the handles from being dead zones. A grid line runs
along the edge of a cell somebody also wants to click, and a five-pixel
strip that swallowed clicks would make the bottom of every row unselectable
— so a press that does not move falls through to the cell underneath.
Below this the grid is the furniture and none of the data.

<storycode:copy id="f-38d5395d7736-ROW_HEIGHT">
/** How far the pointer has to travel before a press on a grid line is a DRAG
 * rather than a click.
 *
 * This is what stops the handles from being dead zones. A grid line runs
 * along the edge of a cell somebody also wants to click, and a five-pixel
 * strip that swallowed clicks would make the bottom of every row unselectable
 * — so a press that does not move falls through to the cell underneath. */
/** Below this the grid is the furniture and none of the data. */
const ROW_HEIGHT = 24;
</storycode:copy>
<a id="f-38d5395d7736-HEAD_HEIGHT"></a>
### `HEAD_HEIGHT`

<storycode:copy id="f-38d5395d7736-HEAD_HEIGHT">
const HEAD_HEIGHT = 22;
</storycode:copy>
<a id="f-38d5395d7736-VISIBLE_ROWS"></a>
### `VISIBLE_ROWS`

<storycode:copy id="f-38d5395d7736-VISIBLE_ROWS">
const VISIBLE_ROWS = 9;
</storycode:copy>
<a id="f-38d5395d7736-MOVE_CLIPBOARD_TYPE"></a>
### `MOVE_CLIPBOARD_TYPE`

<storycode:copy id="f-38d5395d7736-MOVE_CLIPBOARD_TYPE">
const MOVE_CLIPBOARD_TYPE = "application/x-hickory-table-move";

</storycode:copy>
<a id="f-38d5395d7736-clampTo"></a>
### `clampTo`

<storycode:copy id="f-38d5395d7736-clampTo">
const clampTo = (value: number, least: number, most: number) =>
  Math.max(least, Math.min(most, Math.round(value)));

</storycode:copy>
<a id="f-38d5395d7736-TablePanel"></a>
### `TablePanel`

Simple grids opt into an explicit session formula-language choice when their source has no language declaration. Discover available interpreters independently; a failed discovery never hides data. A declared table language stays authoritative. The optional transport lets a local native surface use the same evaluate and trace endpoints through its host, without granting arbitrary networking to the embedded page.

Formula range picking captures the initiating mouse, touch or pen pointer so
release ends the sweep even over another cell or outside the grid. Hit-test the
coordinates within the grid's own document or shadow root because captured
events keep targeting the starting cell. Keep the written reference and its
rectangle visible after release. Store the rectangle independently of the
edited cell, and keep its moving end for keyboard pointing.

Touch and pen also use the sweep to extend ordinary cell selection. Keep
native panning available on unselected cells, and let a second stationary tap
open a cell for editing. Only the pointer that began a sweep can end it.

An undeclared Simple grid offers Python as soon as the author types a formula.
Commit the first formula before enabling the interpreter. If the opened source
already contains equals-prefixed cells, the language picker enables calculation
explicitly so loading or editing old literal data cannot start running it.
A declared language and the session's Formulas off choice still control the grid.
The source retains the expression and receives no language declaration from a
session choice. Formula reference picking uses the same rule during the draft.

For an embedded grid, put the formula and structure controls on opposite
edges of the measured grid. Keep the inputs and command registrations mounted
so moving focus between a cell and its controls preserves the current
selection and formula draft. When a field loses focus, commit through the
same source guard and let the receiving control keep focus.

<storycode:copy id="f-38d5395d7736-TablePanel">
export function TablePanel({
  source,
  header = true,
  delimiter,
  onChange,
  readOnlyMessage = "Written by a document — edit it there.",
  sourceCurrent,
  sourceIdentity,
  formats,
  language: declaredLanguage,
  chooseFormulaLanguage = false,
  formulaApi = api,
  layout,
  onLayout,
  laneRight = false,
  embeddedControls,
  fitProseDefault = false,
  renderCellText,
}: TablePanelProps) {
  const [chosenLanguage, setChosenLanguage] = useState("auto");
  const automaticPython = chooseFormulaLanguage && !declaredLanguage && chosenLanguage === "auto";
  const [languages, setLanguages] = useState<string[]>([]);
  const language = declaredLanguage || (chooseFormulaLanguage && chosenLanguage !== "auto" ? chosenLanguage || undefined : undefined);
  useEffect(() => {
    if (!chooseFormulaLanguage || declaredLanguage) return;
    let live = true;
    void formulaApi.formulaLanguages().then(result => { if (live) setLanguages(result.languages); }).catch(() => { /* Text and editing remain available without formula discovery. */ });
    return () => { live = false; };
  }, [chooseFormulaLanguage, declaredLanguage, formulaApi]);
  // Parsed from the source on every render rather than held as state: the
  // document is the truth, and a second copy here would drift the moment
  // somebody edited the CSV as text instead.
  const parent = `table:${useId()}`;
  const [operationError, setOperationError] = useState("");
  const sourceIsCurrent = () => sourceCurrent?.() ?? true;
  const table: Csv = { ...parseCsv(source, delimiter), formats: readFormats(formats) };
  const width = Math.max(1, columnCount(table));
  const height = Math.max(1, table.rows.length);
  const editable = onChange !== undefined;

  // What the formulas came to. Held here rather than written into the CSV:
  // the file keeps the FORMULA, which is the thing worth reviewing and the
  // thing that still works when the machine has no interpreter. The value is
  // a view of it, recomputed, exactly as a spreadsheet shows a cell.
  const [calculated, setComputed] = useState<{
    values: Record<string, string>;
    errors: Record<string, string>;
    source?: string; language?: string; transport?: typeof formulaApi; status?: "ok" | "failed";
  }>({ values: {}, errors: {} });
  const computed = calculated.source === source && calculated.language === language && calculated.transport === formulaApi
    ? calculated : { values: {} as Record<string, string>, errors: {} as Record<string, string>, source: undefined, language: undefined, status: undefined };
  const [formulaNote, setFormulaNote] = useState<string | null>(null);

  const hasFormulas = table.rows.some((row) => row.some(isFormula));

  useEffect(() => {
    if (!language || !hasFormulas) {
      setComputed({ values: {}, errors: {} });
      setFormulaNote(null);
      return;
    }
    let live = true;
    // A keystroke is not a question. Evaluating on every character would
    // spawn an interpreter per keypress and show numbers flickering through
    // half-typed expressions.
    const timer = window.setTimeout(() => {
      formulaApi.evaluateFormulas(language, table.rows).then(
        (answer) => {
          if (!live) return;
          setComputed({ ...answer, source, language, transport: formulaApi, status: "ok" });
          setFormulaNote(null);
        },
        (error: unknown) => {
          if (!live) return;
          // A missing interpreter is the common case and not a fault: the
          // table still renders and still edits, it just does not compute.
          setComputed({ values: {}, errors: {}, source, language, transport: formulaApi, status: "failed" });
          setFormulaNote(
            error instanceof Error ? error.message : String(error),
          );
        },
      );
    }, 400);
    return () => {
      live = false;
      window.clearTimeout(timer);
    };
    // `source` stands in for the rows, which are rebuilt per render.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [language, source, hasFormulas, formulaApi]);

  // What is selected, which survives losing focus — see the note at the top.
  // A rectangle, whose ANCHOR is the active cell.
  const [selection, setSelection] = useState<Selection | null>(null);
  const active: CellAt | null = selection?.anchor ?? null;
  // Whether the active cell is being typed into. Selected-and-not-editing is
  // the state a spreadsheet spends most of its time in.
  const [editing, setEditing] = useState(false);
  const [draft, setDraft] = useState("");
  // Which surface began the edit, so focus is not yanked out from under the
  // formula bar the moment typing there turns editing on.
  const [entryFrom, setEntryFrom] = useState<"grid" | "bar">("grid");
  // Ctrl+` — show every formula's text instead of its value, which is how you
  // read a sheet somebody else built.
  const [showFormulas, setShowFormulas] = useState(false);
  // The cell whose turn it is, while somebody is stepping through the
  // formulas. Null when the debugger is closed.
  const [stepping, setStepping] = useState<FormulaStep | null>(null);
  const [debugging, setDebugging] = useState(false);
  // Whether the size indicator has been opened to type a new size into.
  const [sizing, setSizing] = useState(false);
  // Where the right-click menu is, in viewport coordinates, or null.
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);

  const { gridRef, size, resize, fitProse, setFitProse, columnWidth, rowHeight, widen, heighten } =
    useTableLayout(layout, onLayout, fitProseDefault, source);
  /** How tall the scrolling box is: what was remembered, or the first nine
   * rows once there are more than nine, or nothing at all for a table that
   * fits. Summed rather than multiplied, because a row that was dragged
   * taller has to still be a whole row when it is one of the nine. */
  const gridHeight =
    size.height ??
    (height > VISIBLE_ROWS
      ? Array.from({ length: VISIBLE_ROWS }, (_, row) => rowHeight(row)).reduce(
          (total, each) => total + each,
          HEAD_HEIGHT,
        )
      : undefined);

  const inputRef = useRef<HTMLInputElement | null>(null);
  const barRef = useRef<HTMLInputElement | null>(null);
  const selectedRef = useRef<HTMLElement | null>(null);
  // Which axis a drag is sweeping: cells, whole rows, or whole columns. Null
  // when nothing is being dragged.
  const dragging = useRef<Selection["kind"] | null>(null);
  // Where the last pointed-at reference landed in the draft, so the next
  // click replaces it instead of piling up beside it. See lib/formulaPoint.ts.
  const pointed = useRef<PointedAt | null>(null);
  const [reference, setReference] = useState<Selection | null>(null);
  // Where to leave the caret after a reference is written in. Applied in an
  // effect because the input has not re-rendered with the new text yet.
  const [caretWanted, setCaretWanted] = useState<number | null>(null);
  const arrowCaret = useRef<{ x: number; edge: number } | null>(null);
  const preferredCaretX = useRef<number | null>(null);
  const cut = useRef<{ from: CellAt; rows: number; columns: number } | null>(
    null,
  );

  // A field blur already has a focus destination. Restoring the selected
  // cell in that case would take focus back from prose or a table control.
  const skipCellFocus = useRef(false);
  const activeInput = () =>
    entryFrom === "bar" ? barRef.current : inputRef.current;

  useEffect(() => {
    const skip = skipCellFocus.current;
    skipCellFocus.current = false;
    if (!selection || skip) return;
    if (editing) {
      if (entryFrom === "grid") inputRef.current?.focus();
    } else {
      selectedRef.current?.focus();
    }
  }, [selection, editing, entryFrom, embeddedControls]);

  useEffect(() => {
    if (caretWanted === null) return;
    const input = activeInput();
    if (input) {
      input.focus();
      const request = arrowCaret.current;
      let caret = caretWanted;
      if (request) {
        const widths = tableTextMeasure(input);
        try { caret = request.edge < 0 ? input.value.length : request.edge > 0 ? 0 : tableCaretOffset(input.value, request.x, widths.measure); }
        finally { widths.dispose(); }
      }
      input.setSelectionRange(caret, caret);
    }
    arrowCaret.current = null;
    setCaretWanted(null);
    // `activeInput` is read, not depended on: it is a getter over two refs.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [caretWanted, draft, selection]);

  // A drag ends wherever the button comes up, including outside the grid —
  // otherwise releasing over the toolbar leaves the grid selecting forever.
  useEffect(() => {
    const up = () => {
      dragging.current = null;
    };
    window.addEventListener("mouseup", up);
    return () => window.removeEventListener("mouseup", up);
  }, []);

  const apply = useCallback(
    (next: Csv, inferFormat = true, actor?: UiActor): boolean => {
      if (!sourceIsCurrent()) { setOperationError("Table source changed or closed. Reopen its current rendering before editing."); return false; }
      if (formats !== undefined) {
        const detected = { ...next.formats };
        const rows = next.rows.map((row, r) => row.map((raw, c) => {
          const money = currencyInput(raw);
          if (!money) return raw;
          if (inferFormat) detected[cellLabel(c, r)] = money.format;
          return money.value;
        }));
        next = { ...next, formats: detected, rows };
      }
      const text = writeCsv(next);
      const nextFormats = writeFormats(next.formats);
      // A write that changes nothing still marks the document dirty and still
      // lands in the undo history, which is how pressing Delete on already
      // empty cells ends up as a commit somebody has to explain.
      if (text !== source || (formats !== undefined && nextFormats !== formats)) {
        if (actor?.kind === "agent") onChange?.(text, formats === undefined ? undefined : nextFormats, actor);
        else if (formats === undefined) onChange?.(text);
        else onChange?.(text, nextFormats);
      }
      return true;
    },
    [onChange, source, formats, sourceCurrent],
  );

  const fill = useTableFill({ table, selection, revision: `${source}\0${formats ?? ""}`, language, gridRef,
    onFill: (next, range) => { apply(next, false); setSelection(range); } });

  // Structural edits rebase references only after formulas have been enabled.
  const insertTableRow = (current: Csv, at: number) =>
    language
      ? insertRowWithFormulaReferences(current, at)
      : insertRow(current, at);
  const insertTableColumn = (current: Csv, at: number) =>
    language
      ? insertColumnWithFormulaReferences(current, at)
      : insertColumn(current, at);

  /** Write the draft into the cell it belongs to, if it changed anything. */
  const commit = useCallback(
    (at: CellAt, value: string, actor?: UiActor) => {
      if (cellAt(table, at.row, at.column) === value) return true;
      const applied = apply(withCell(table, at.row, at.column, value), true, actor);
      if (applied && automaticPython && !hasFormulas && isFormula(value)) setChosenLanguage("python");
      return applied;
    },
    [apply, table, automaticPython, hasFormulas],
  );

  /** Commit whatever is being typed and leave edit mode, keeping the cell
   * selected so the toolbar still has something to act on.
   *
   * Every act that moves the selection goes through this rather than merely
   * turning editing off. Dropping the edit instead would lose it silently:
   * the input unmounts the moment editing ends, and React sends no blur to a
   * field that is no longer there — so the blur this used to rely on never
   * arrives when a drag begins somewhere else. */
  const stopEditing = () => {
    if (editing && active) commit(active, draft);
    setEditing(false);
    setReference(null);
  };

  const leaveField = () => {
    skipCellFocus.current = editing;
    stopEditing();
  };

  /** Make a cell active without typing into it — a click, an arrow, a header. */
  const select = (row: number, column: number) => {
    stopEditing();
    setSelection(cellSelection(row, column));
  };

  /** Reach the current selection out to another cell: a drag, or a shift-click.
   * With nothing selected yet there is no anchor to reach from, so this is a
   * plain selection instead. */
  const extend = (row: number, column: number) => {
    stopEditing();
    setSelection((current) =>
      current
        ? extendTo(current, row, column, height, width)
        : cellSelection(row, column),
    );
  };

  /** Start typing into a cell. `seed` replaces its contents, as typing over a
   * selected cell does in every spreadsheet; absent, the cell's own text is
   * the starting point, which is what F2 and a double-click mean. */
  const edit = (
    row: number,
    column: number,
    seed?: string,
    from: "grid" | "bar" = "grid",
  ) => {
    if (!editable) return;
    preferredCaretX.current = null;
    setSelection(cellSelection(row, column));
    setDraft(seed ?? cellAt(table, row, column));
    setEntryFrom(from);
    setEditing(true);
    // A new edit has pointed at nothing yet; the last edit's reference is not
    // this one's to replace.
    pointed.current = null;
    setReference(null);
  };

  // Retain the original visual goal across short cells; only explicit caret
  // activity or editing clears it. A clamped destination is not a new goal.
  // Arrow entry continues editing with a collapsed caret. Enter/Tab below
  // retain commit-and-select; range extension remains a Shift-arrow operation.
  const arrowAndMove = (at: CellAt, dRow: number, dColumn: number, input: HTMLInputElement) => {
    if (!commit(at, draft)) return;
    const row = Math.max(0, Math.min(at.row + dRow, height - 1));
    const column = Math.max(0, Math.min(at.column + dColumn, width - 1));
    if (row === at.row && column === at.column) return;
    const widths = tableTextMeasure(input);
    try {
      const offset = input.selectionDirection === "backward" ? input.selectionStart ?? 0 : input.selectionEnd ?? 0;
      const measured = widths.measure(input.value.slice(0, offset));
      const goal = dColumn === 0 ? preferredCaretX.current ?? measured : measured;
      arrowCaret.current = { x: goal, edge: dColumn };
      // Resolve against the destination's font after its input mounts: a header
      // can have different glyph widths from the body row beneath it.
      edit(row, column); preferredCaretX.current = dColumn === 0 ? goal : null; setCaretWanted(0);
    } finally { widths.dispose(); }
  };

  const moveTo = (row: number, column: number) => {
    const next = {
      row: Math.max(0, Math.min(row, height - 1)),
      column: Math.max(0, Math.min(column, width - 1)),
    };
    setSelection(cellSelection(next.row, next.column));
    return next;
  };

  /** Commit and step, which is what Enter and Tab do while editing. The cell
   * arrived at is selected rather than open: Excel commits, Sheets commits,
   * and an editor that opened the next cell would swallow the next keystroke
   * as a replacement of whatever was already there. */
  const commitAndMove = (at: CellAt, dRow: number, dColumn: number) => {
    commit(at, draft);
    moveTo(at.row + dRow, at.column + dColumn);
    setEditing(false);
    setReference(null);
  };

  /**
   * What was selected before a press on a grid line.
   *
   * A double-click is two clicks, and the first of them cannot know the second
   * is coming — so the tap it fires has already moved the selection by the
   * time "fit" is the answer. Rather than delay every tap behind a
   * double-click timer, which would make an ordinary press on a line feel
   * broken, the press remembers and the fit puts it back.
   */
  const beforePress = useRef<Selection | null | undefined>(undefined);

  /** A press on a line that turned out to be a click: select what it is
   * beside, remembering what was selected in case a fit follows. */
  const tapped = (take: () => void) => () => {
    beforePress.current = selection;
    take();
  };

  /**
   * A double-click: fit, and give back the selection the press moved.
   * Resizing is not a way of choosing something.
   *
   * `undefined` means no press of this double-click moved anything — a
   * read-only table, where the cell handles have no tap at all — and then the
   * selection is left exactly as it is rather than cleared. Restoring
   * something nobody took would be the same bug the other way round.
   */
  const fitted = (fit: () => void) => () => {
    fit();
    if (beforePress.current !== undefined) setSelection(beforePress.current);
    beforePress.current = undefined;
  };

  // Double-click measures rendered content, then stores a manual width.
  const fitColumn = (column: number) => {
    const cells = gridRef.current?.querySelectorAll<HTMLElement>(
      `[data-column="${column}"]`,
    );
    if (!cells || cells.length === 0) return;
    widen(
      column,
      clampTo(
        intrinsic(cells, "width") + FIT_BORDER + FIT_ANTI_CLIP,
        MIN_COLUMN_WIDTH,
        MAX_COLUMN_WIDTH,
      ),
    );
  };

  /** Row headers fit the selection saved before the first click. */
  const fitRow = (row: number, selected = false) =>
    resize({
      ...size,
      heights: {
        ...size.heights,
        ...fittedRows(
          gridRef.current, row,
          selected ? (beforePress.current === undefined ? selection : beforePress.current) : null,
        ),
      },
    });

  /** Take the whole table — the corner box, and Ctrl+A. */
  const selectAll = () => {
    stopEditing();
    setSelection(allSelection(height, width));
  };

  /** Take a whole column, from its letter. Shift reaches from whatever is
   * already selected, which is how three columns are taken without a drag. */
  const takeColumn = (column: number, shift: boolean) => {
    if (shift && selection) return extend(height - 1, column);
    stopEditing();
    setSelection(columnSelection(column, height));
  };

  /** The same for a whole row, from its number. */
  const takeRow = (row: number, shift: boolean) => {
    if (shift && selection) return extend(row, width - 1);
    stopEditing();
    setSelection(rowSelection(row, width));
  };

  /**
   * Whether a click on another cell would mean "put its reference here".
   *
   * The first formula draft can pick references before its commit enables Python.
   */
  const pointing =
    editable && editing && (language !== undefined || automaticPython && !hasFormulas) && isFormula(draft);

  // Use one rectangle for the inserted label, its highlight, and the next
  // keyboard step. Keeping the focus preserves the direction of a reverse drag.
  const pointRangeTo = (from: CellAt, row: number, column: number): boolean => {
    if (!pointing) return false;
    const range = extendTo(cellSelection(from.row, from.column), row, column, height, width);
    if (isSingleCell(range) && active?.row === row && active.column === column) return false;
    const caret = activeInput()?.selectionStart ?? draft.length;
    const written = pointAt(draft, caret, selectionLabel(range), pointed.current);
    if (!written) return false;
    setDraft(written.text);
    pointed.current = written.pointed;
    setCaretWanted(written.caret);
    setReference(range);
    return true;
  };
  const pointTo = (row: number, column: number) => pointRangeTo({ row, column }, row, column);
  const referenceKind = reference && (isSingleCell(reference) ? "cell" : "range");

  const pointerSweep = useRef<{ id: number; from: CellAt; focus: CellAt; point: boolean; moved: boolean } | null>(null);
  const lastTouch = useRef<{ at: CellAt; time: number } | null>(null);
  const startSweep = (event: React.PointerEvent<HTMLTableCellElement>, row: number, column: number) => {
    const mouse = event.pointerType === "mouse";
    if (!event.isPrimary || event.button !== 0 || pointerSweep.current || !editable
      || (event.target as HTMLElement).closest("input,button")) return;
    if (mouse && (!pointing || !pointTo(row, column))) return;

    event.preventDefault();
    event.stopPropagation();
    event.currentTarget.setPointerCapture(event.pointerId);
    const from = { row, column };
    pointerSweep.current = { id: event.pointerId, from, focus: from, point: pointing, moved: false };
    if (!pointing) select(row, column);
    else if (!mouse) pointTo(row, column);
  };
  const clearSweep = (event: React.PointerEvent<HTMLTableCellElement>) => {
    if (pointerSweep.current?.id === event.pointerId) pointerSweep.current = null;
  };
  const updateSweep = (event: React.PointerEvent<HTMLTableCellElement>) => {
    const sweep = pointerSweep.current;
    if (!sweep || sweep.id !== event.pointerId) return;
    const scope = event.currentTarget.getRootNode() as Document | ShadowRoot;
    const target = scope.elementFromPoint(event.clientX, event.clientY)?.closest<HTMLTableCellElement>("td[data-fill-row]");
    if (!target || target.closest("table") !== gridRef.current) return;
    const row = Number(target.dataset.fillRow), column = Number(target.dataset.fillColumn);
    if (row === sweep.focus.row && column === sweep.focus.column) return;

    sweep.focus = { row, column };
    sweep.moved = true;
    if (sweep.point) pointRangeTo(sweep.from, row, column);
    else setSelection(extendTo(cellSelection(sweep.from.row, sweep.from.column), row, column, height, width));
  };
  const moveSweep = (event: React.PointerEvent<HTMLTableCellElement>) => {
    // A buttonless move can follow a release outside the browser window.
    if (event.pointerType === "mouse" && !(event.buttons & 1)) clearSweep(event);
    else updateSweep(event);
  };
  const finishSweep = (event: React.PointerEvent<HTMLTableCellElement>) => {
    const sweep = pointerSweep.current;
    if (!sweep || sweep.id !== event.pointerId) return;
    if (sweep.point) updateSweep(event);
    clearSweep(event);
    if (!sweep.point && !sweep.moved) {
      const previous = lastTouch.current, now = Date.now();
      if (previous && previous.at.row === sweep.from.row && previous.at.column === sweep.from.column && now - previous.time < 400) edit(sweep.from.row, sweep.from.column);
      lastTouch.current = { at: sweep.from, time: now };
    } else lastTouch.current = null;
  };

  // Each navigation step replaces the last reference; edges swallow the step.
  const pointBy = (dRow: number, dColumn: number, caret: number): boolean => {
    if (!pointing || !active) return false;
    const from = reference?.focus ?? active;
    const target = {
      row: Math.max(0, Math.min(from.row + dRow, height - 1)),
      column: Math.max(0, Math.min(from.column + dColumn, width - 1)),
    };
    if (
      reference &&
      target.row === from.row &&
      target.column === from.column
    )
      return true;
    const written = pointAt(
      draft,
      caret,
      cellLabel(target.column, target.row),
      pointed.current,
    );
    if (!written) return false;
    setDraft(written.text);
    pointed.current = written.pointed;
    setCaretWanted(written.caret);
    setReference(cellSelection(target.row, target.column));
    return true;
  };

  // Up/Down point; Left/Right point at edges and otherwise move the caret.
  const pointKey = (event: React.KeyboardEvent<HTMLInputElement>): boolean => {
    if (!pointing) return false;
    const field = event.currentTarget;
    const start = field.selectionStart ?? draft.length;
    const end = field.selectionEnd ?? start;
    const collapsed = start === end;
    // The caret cannot usefully sit before the `=`: a Left at the very start
    // points, inserting where the first operand goes.
    const caret = Math.max(start, Math.min(1, draft.length));
    const live =
      reference !== null &&
      pointed.current !== null &&
      collapsed &&
      start === pointed.current.end;
    switch (event.key) {
      case "ArrowUp":
        return pointBy(-1, 0, caret);
      case "ArrowDown":
        return pointBy(1, 0, caret);
      case "ArrowLeft":
        if (!live && !(collapsed && start <= 1)) return false;
        return pointBy(0, -1, caret);
      case "ArrowRight":
        if (!live && !(collapsed && start >= draft.length)) return false;
        return pointBy(0, 1, caret);
      default:
        return false;
    }
  };

  /** What typing into the open cell does: the text changes, and any pointer
   * is dropped — the next arrow leaves from the edited cell again, and the
   * next click writes a fresh reference rather than replacing the last. */
  const typed = (text: string) => {
    preferredCaretX.current = null;
    setReference(null);
    setDraft(text);
  };

  /**
   * The selected rectangle, as cells.
   *
   * What goes on the clipboard, and what "− Row" would take: the same
   * rectangle the grid is drawing, read out of the table rather than out of
   * anything the clipboard has to be told about separately.
   */
  const blockOf = (of: Selection): string[][] =>
    rowsIn(of).map((row) =>
      columnsIn(of).map((column) => cellAt(table, row, column)),
    );

  /**
   * Ctrl+C, and Ctrl+X, over a selection that is not being typed into.
   *
   * Both flavours go on, because the other end of this is almost never this
   * app: tab-separated text is what a spreadsheet reads, and a real `<table>`
   * is what Excel, Word and Sheets read when they want structure. See
   * lib/tableClipboard.ts.
   *
   * Answers whether it wrote anything, so the caller only takes the event
   * away from the browser when there was something to take it for.
   */
  const copyOut = (clipboard: TableClipboard | null | undefined): boolean => {
    if (!selection || !clipboard) return false;
    const block = blockOf(selection);
    clipboard.setData("text/plain", toTabSeparated(block));
    clipboard.setData("text/html", toHtmlTable(block));
    return true;
  };

  /**
   * Ctrl+V over a selection.
   *
   * Anchored at the anchor and NOT stretched to fill the selection: a
   * spreadsheet repeats a small block to fill a bigger selection, which is a
   * clever rule that silently writes cells nobody looked at. What lands is
   * what was on the clipboard, and the selection afterwards is exactly the
   * cells it wrote — so the first thing you see is what changed, and one
   * Delete puts it back.
   */
  const pasteIn = (clipboard: TableClipboard | null | undefined, actor?: UiActor): boolean => {
    if (!editable || !selection || !clipboard) return false;
    const block = parseClipboardTable(
      clipboard.getData("text/html"),
      clipboard.getData("text/plain"),
    );
    if (!block || block.length === 0) return false;
    const at = selection.anchor;
    let next = pasteBlock(table, at.row, at.column, block);
    if (cut.current && clipboard.getData(MOVE_CLIPBOARD_TYPE) === "1") {
      const moved = cut.current;
      next = {
        ...next,
        rows: next.rows.map((fields) =>
          fields.map((field) =>
            moveFormulaReferences(
              field,
              moved.from,
              { rows: moved.rows, columns: moved.columns },
              at,
            ),
          ),
        ),
      };
      cut.current = null;
    }
    if (!apply(next, false, actor)) return false;
    const tall = block.length;
    const wide = block.reduce((widest, row) => Math.max(widest, row.length), 0);
    setSelection(
      extendTo(
        cellSelection(at.row, at.column),
        at.row + tall - 1,
        at.column + wide - 1,
        // The table this reaches over is the one the paste just made, not the
        // one it landed in — clamping to the old size would leave the
        // selection short of what was written.
        Math.max(height, at.row + tall),
        Math.max(width, at.column + wide),
      ),
    );
    return true;
  };

  // Formatting is a view; editing and formula evaluation use raw values.
  const shownAt = (row: number, column: number): string => {
    const raw = cellAt(table, row, column);
    const label = cellLabel(column, row);
    if (isFormula(raw) && showFormulas) return raw;
    return displayNumber(isFormula(raw) ? computed.values[label] ?? raw : raw, table.formats?.[label]);
  };

  /** Keys handled by a selected-but-not-editing cell: the spreadsheet ones. */
  const onSelectedKeyDown = (event: React.KeyboardEvent, at: CellAt) => {
    const key = event.key;
    if (embeddedControls === "overlay" && key === "Escape") {
      // Keep the selection while exposing the headers beneath the controls.
      if (event.currentTarget instanceof HTMLElement) event.currentTarget.blur();
      return;
    }
    if (embeddedControls === "overlay" && key === " " && event.ctrlKey) {
      event.preventDefault();
      takeColumn(at.column, false);
      return;
    }
    if (
      key === "ArrowUp" ||
      key === "ArrowDown" ||
      key === "ArrowLeft" ||
      key === "ArrowRight"
    ) {
      event.preventDefault();
      // Shift REACHES rather than moves, which is how a range is made without
      // a mouse — and the only way to make one on a keyboard at all.
      const from = event.shiftKey && selection ? selection.focus : at;
      const row =
        from.row + (key === "ArrowDown" ? 1 : key === "ArrowUp" ? -1 : 0);
      const column =
        from.column + (key === "ArrowRight" ? 1 : key === "ArrowLeft" ? -1 : 0);
      if (event.shiftKey) extend(row, column);
      else if (editable) {
        const next = moveTo(row, column);
        edit(next.row, next.column);
        setCaretWanted(key === "ArrowLeft" ? cellAt(table, next.row, next.column).length : 0);
      } else moveTo(row, column);
    } else if (key === "a" && (event.ctrlKey || event.metaKey)) {
      event.preventDefault();
      selectAll();
    } else if (key === "Tab") {
      event.preventDefault();
      moveTo(at.row, at.column + (event.shiftKey ? -1 : 1));
    } else if (key === "Enter" || key === "F2") {
      // Enter opens the cell, as it does in Sheets. F2 is Excel's chord for
      // the same thing and costs one line to honour.
      event.preventDefault();
      edit(at.row, at.column);
    } else if (key === "Delete" || key === "Backspace") {
      event.preventDefault();
      // Everything selected, not just the anchor: a range you can make is a
      // range you expect Delete to empty.
      if (editable && selection) apply(clearCells(table, cellsIn(selection)));
    } else if (
      // A printable character replaces the cell, which is the fastest thing a
      // spreadsheet does and the one people miss most when it is absent.
      key.length === 1 &&
      !event.ctrlKey &&
      !event.metaKey &&
      !event.altKey
    ) {
      event.preventDefault();
      edit(at.row, at.column, key);
    }
  };

  const selectedRaw = active ? cellAt(table, active.row, active.column) : "";
  const barValue = editing ? draft : selectedRaw;
  const selectedProblem = active
    ? computed.errors[cellLabel(active.column, active.row)]
    : undefined;

  // Which rows and columns a "− Row" or "− Column" would take. Removing every
  // one of them is refused rather than offered: a table with no rows left is
  // not something anybody meant to ask for, and it is what a column selection
  // would do to one.
  const selectedRows = selection ? rowsIn(selection) : [];
  const selectedColumns = selection ? columnsIn(selection) : [];
  const canRemoveRows = selectedRows.length > 0 && selectedRows.length < height;
  const canRemoveColumns =
    selectedColumns.length > 0 && selectedColumns.length < width;

  /**
   * Open the right-click menu over a cell.
   *
   * A right-click on a cell OUTSIDE the current selection selects it first,
   * which is what every spreadsheet does and what stops "Delete row" from
   * quietly meaning some other row that was selected a minute ago. A
   * right-click INSIDE the selection leaves the sweep alone, because taking a
   * three-row selection apart to act on three rows is the opposite of what
   * was asked for.
   */
  const openMenu = (
    event: React.MouseEvent,
    row: number,
    column: number,
    take?: "row" | "column",
  ) => {
    if (!editable) return;
    event.preventDefault();
    if (!selection || !containsCell(selection, row, column)) {
      stopEditing();
      setSelection(
        take === "row"
          ? rowSelection(row, width)
          : take === "column"
            ? columnSelection(column, height)
            : cellSelection(row, column),
      );
    }
    setMenu({ x: event.clientX, y: event.clientY });
  };

  /** Run what the menu was clicked for, against the current selection. */
  const runMenu = (action: string, actor?: UiActor) => {
    setMenu(null);
    if (!selection) return;
    const rows = rowsIn(selection);
    const columns = columnsIn(selection);
    stopEditing();
    switch (action) {
      case "insert-rows-above":
        apply(times(table, rows.length, (t) => insertTableRow(t, rows[0])), true, actor);
        break;
      case "insert-rows-below":
        apply(
          times(table, rows.length, (t) =>
            insertTableRow(t, rows[rows.length - 1] + 1),
          ), true, actor,
        );
        break;
      case "insert-columns-left":
        apply(
          times(table, columns.length, (t) => insertTableColumn(t, columns[0])), true, actor,
        );
        break;
      case "insert-columns-right":
        apply(
          times(table, columns.length, (t) =>
            insertTableColumn(t, columns[columns.length - 1] + 1),
          ), true, actor,
        );
        break;
      case "delete-rows":
        apply(removeRows(table, rows), true, actor);
        setSelection(null);
        break;
      case "delete-columns":
        apply(removeColumns(table, columns), true, actor);
        setSelection(null);
        break;
    }
  };

  // While stepping: the cell whose turn it is, and the cells it read. Both by
  // label, which is what the host answers in.
  const steppingAt = useMemo(
    () => (stepping ? parseCellLabel(stepping.cell) : null),
    [stepping],
  );
  const steppingReads = useMemo(
    () => new Set(stepping?.bindings.map((binding) => binding.cell) ?? []),
    [stepping],
  );
  const onStep = useCallback(
    (step: FormulaStep | null) => setStepping(step),
    [],
  );

  const computation = !language || !hasFormulas ? "not_applicable" : computed.source === source && computed.language === language ? computed.status ?? "pending" : "pending";
  const revision = useUiRevision(() => [sourceIdentity, source, formats, language, header, selection, editing, draft, computed, showFormulas, debugging, stepping, sizing, menu, size, fitProse, sourceIsCurrent(), operationError]);
  const commands: { key: string; command: UiCommand }[] = [];
  const index = { type: "number" as const, minimum: 0, maximum: 1000000, integer: true };
  const add = (key: string, label: string, parameters: UiCommand["parameters"], enabled: boolean, execute: UiCommand["execute"], mutates = false) => commands.push({ key: `${parent}:${key}`, command: { label, parent, subject: parent, parameters, prerequisites: [], read: () => ({ revision: revision(), enabled: enabled && (!mutates || sourceIsCurrent()), reason: !sourceIsCurrent() ? "Owning source changed, closed or became read-only" : !enabled ? "Select a valid target and commit/cancel any current edit first" : undefined }), execute } });
  const written = (ok: boolean, actor: UiActor): UiOutcome => ok ? { status: "completed", value: { source_write: "handler dispatched; inspect actual source", actor, saved: "not established", verification: "not requested" } } : { status: "unavailable", reason: "The owning table refused a stale source write" };
  add("read", "Read table controller state bytes", { offset: { ...index, maximum: 1000000000 }, limit: { ...index, minimum: 1, maximum: 8192 } }, true, async args => {
    const bytes = new TextEncoder().encode(JSON.stringify({ source_identity: sourceIdentity ?? null, rows: height, columns: width, header, editable, selection, editing, draft: editing ? draft : null, show_formulas: showFormulas, formula_note: formulaNote, computation, debugging, stepping, sizing, menu_open: !!menu, layout: size, fit_prose: fitProse, write_scope_current: sourceIsCurrent(), error: operationError, scope: "Local table controller state; formula values and dispatched writes are not independent verification" }));
    const offset = args.offset as number, end = Math.min(offset + (args.limit as number), bytes.length);
    if (offset > bytes.length) return { status: "unavailable", reason: "Offset outside table state" };
    return { status: "completed", value: { bytes: Array.from(bytes.slice(offset, end)), encoding: "JSON UTF-8", offset, total_bytes: bytes.length, next_offset: end < bytes.length ? end : null } };
  });
  add("cells", "Read table cell region bytes", { row: index, column: index, rows: { ...index, minimum: 1, maximum: 64 }, columns: { ...index, minimum: 1, maximum: 64 }, offset: { ...index, maximum: 1000000000 }, limit: { ...index, minimum: 1, maximum: 8192 } }, true, async args => {
    const row = args.row as number, column = args.column as number;
    if (row >= height || column >= width) return { status: "unavailable", reason: "Region begins outside the observed table" };
    const cells = [];
    for (let r = row; r < Math.min(height, row + (args.rows as number)); r++) for (let c = column; c < Math.min(width, column + (args.columns as number)); c++) cells.push({ row: r, column: c, label: cellLabel(c, r), raw: cellAt(table, r, c), displayed: shownAt(r, c), error: computed.errors[cellLabel(c, r)] ?? null });
    const bytes = new TextEncoder().encode(JSON.stringify({ cells, total_rows: height, total_columns: width, write_scope_current: sourceIsCurrent(), computation, scope: "Zero-based coordinates; explicit current region only; not a document edit baseline" }));
    const offset = args.offset as number, end = Math.min(offset + (args.limit as number), bytes.length);
    if (offset > bytes.length) return { status: "unavailable", reason: "Offset outside table region" };
    return { status: "completed", value: { bytes: Array.from(bytes.slice(offset, end)), encoding: "JSON UTF-8", offset, total_bytes: bytes.length, next_offset: end < bytes.length ? end : null } };
  });
  add("select", "Select table cell or range", { row: index, column: index, extend: { type: "boolean" } }, !editing, async args => {
    if ((args.row as number) >= height || (args.column as number) >= width) return { status: "unavailable", reason: "Cell outside current table" };
    if (args.extend) extend(args.row as number, args.column as number); else select(args.row as number, args.column as number);
    return { status: "completed", value: { selection_changed: true } };
  });
  add("select-row", "Select table row", { row: index, extend: { type: "boolean" } }, !editing, async args => { if ((args.row as number) >= height) return { status: "unavailable", reason: "Row outside table" }; takeRow(args.row as number, args.extend as boolean); return { status: "completed", value: { selection_changed: true } }; });
  add("select-column", "Select table column", { column: index, extend: { type: "boolean" } }, !editing, async args => { if ((args.column as number) >= width) return { status: "unavailable", reason: "Column outside table" }; takeColumn(args.column as number, args.extend as boolean); return { status: "completed", value: { selection_changed: true } }; });
  add("select-all", "Select all table cells", {}, !editing, async () => { selectAll(); return { status: "completed", value: { selection_changed: true } }; });
  add("write", "Write table cell contents", { row: index, column: index, value: { type: "string", maxLength: 1048576 } }, editable && !editing, async (args, actor) => {
    const row = args.row as number, column = args.column as number;
    if (row >= height || column >= width) return { status: "unavailable", reason: "Cell outside table; resize/add first" };
    return written(commit({ row, column }, args.value as string, actor), actor);
  }, true);
  add("commit", "Commit pending table cell edit", {}, editable && editing && !!active, async (_args, actor) => { if (!active) return { status: "unavailable", reason: "No active cell" }; const ok = commit(active, draft, actor); if (ok) { setEditing(false); setReference(null); } return written(ok, actor); }, true);
  add("cancel-edit", "Cancel pending table cell edit", {}, editing, async () => { setDraft(selectedRaw); setEditing(false); setReference(null); return { status: "completed", value: { draft_cancelled: true, source_written: false } }; });
  if (editable) {
    add("add-row", "Add table row", {}, !editing, async (_args, actor) => written(apply(insertTableRow(table, height), true, actor), actor), true);
    add("add-column", "Add table column", {}, !editing, async (_args, actor) => written(apply(insertTableColumn(table, width), true, actor), actor), true);
    add("menu", "Set table context menu visibility", { open: { type: "boolean" } }, !!selection && !editing, async args => { setMenu(args.open ? { x: 16, y: 16 } : null); return { status: "completed", value: { open: args.open } }; });
    if (menu && selection) for (const item of tableMenuItems({ rows: selectedRows, columns: selectedColumns, height, width })) add(`menu:${item.id}`, item.label, {}, !item.disabled && !editing, async (_args, actor) => { runMenu(item.id, actor); return { status: "completed", value: { source_write: "handler dispatched; inspect actual source", actor } }; }, true);
    add("fill", "Fill table selection to cell", { row: index, column: index }, !!selection && !editing, async (args, actor) => {
      if (!selection) return { status: "unavailable", reason: "Select a seed region first" };
      const target = fillExtent(table, selection, { row: args.row as number, column: args.column as number });
      const ok = apply(fillTable(table, selection, target, language || false), false, actor); if (ok) setSelection(target);
      return written(ok, actor);
    }, true);
    add("size", "Set table size dialog visibility", { open: { type: "boolean" } }, !editing, async args => { setSizing(args.open as boolean); return { status: "completed", value: args.open }; });
  }
  if (editable && language) {
    add("formulas", "Set table formula visibility", { show: { type: "boolean" } }, true, async args => { setShowFormulas(args.show as boolean); return { status: "completed", value: args.show }; });
    if (hasFormulas) add("debug", "Set formula debugger visibility", { open: { type: "boolean" } }, true, async args => { setDebugging(args.open as boolean); return { status: "completed", value: args.open }; });
  }

  add("column-width", "Resize table column", { column: index, pixels: { type: "number", minimum: MIN_COLUMN_WIDTH, maximum: MAX_COLUMN_WIDTH } }, true, async args => { if ((args.column as number) >= width) return { status: "unavailable", reason: "Column outside table" }; widen(args.column as number, args.pixels as number); return { status: "completed", value: { layout_change_requested: true } }; });
  add("row-height", "Resize table row", { row: index, pixels: { type: "number", minimum: MIN_ROW_HEIGHT, maximum: 2000 } }, true, async args => { if ((args.row as number) >= height) return { status: "unavailable", reason: "Row outside table" }; heighten(args.row as number, args.pixels as number); return { status: "completed", value: { layout_change_requested: true } }; });
  add("fit-column", "Fit table column to rendered contents", { column: index }, true, async args => { if ((args.column as number) >= width) return { status: "unavailable", reason: "Column outside table" }; fitColumn(args.column as number); return { status: "completed", value: { layout_measurement_requested: true } }; });
  add("fit-row", "Fit table row to rendered contents", { row: index }, true, async args => { if ((args.row as number) >= height) return { status: "unavailable", reason: "Row outside table" }; fitRow(args.row as number); return { status: "completed", value: { layout_measurement_requested: true } }; });
  useUiCommands(commands);
  useTableGestureActions({ parent, revision, current: sourceIsCurrent, editable, selected: !!selection, editing, pointing: !!pointing, rows: height, columns: width,
    begin: (row, column, from) => edit(row, column, undefined, from), change: typed, input: activeInput, viewport: () => gridRef.current?.closest<HTMLElement>(".table-panel__scroll") ?? null, copy: copyOut, paste: pasteIn,
    point: (row, column, endRow, endColumn) => pointRangeTo({ row, column }, endRow, endColumn), resize: next => resize({ ...size, height: next }) });
  const rowNumber = (row: number, lane = false) => (
    <th
      scope="row"
      className={`table-panel__gutter${lane ? " table-panel__gutter--lane" : ""}${
        selection && containsCell(selection, row, selection.anchor.column)
          ? " table-panel__gutter--active"
          : ""
      }${
        selection?.kind === "rows" && rowsIn(selection).includes(row)
          ? " table-panel__gutter--taken"
          : ""
      }`}
      data-tip={`Row ${row + 1} — click to select it, drag for more`}
      onMouseDown={(event) => {
        // Selecting on the mousedown is what makes a drag possible at all —
        // by the time a click arrives the sweep is over. The click below is
        // the same act for a pointer that sends no mousedown.
        if (event.button === 2) return;
        event.preventDefault();
        dragging.current = "rows";
        takeRow(row, event.shiftKey);
      }}
      onMouseEnter={() => {
        if (dragging.current === "rows") extend(row, width - 1);
      }}
      onClick={(event) => takeRow(row, event.shiftKey)}
      onContextMenu={(event) => openMenu(event, row, 0, "row")}
    >
      {row + 1}
      <Resizer
        axis="row"
        size={() => rowHeight(row)}
        least={MIN_ROW_HEIGHT}
        onResize={(next) => heighten(row, next)}
        onTap={tapped(() => takeRow(row, false))}
        onFit={fitted(() => fitRow(row, true))}
      />
    </th>
  );

  return (
    <div
      className={`table-panel${fitProse ? " table-panel--fit-prose" : ""}`}
      data-testid="table-panel"
      data-embedded-table={embeddedControls}
      tabIndex={embeddedControls ? 0 : undefined}
      style={
        {
          "--table-row-height": `${ROW_HEIGHT}px`,
          "--table-head-height": `${HEAD_HEIGHT}px`,
        } as React.CSSProperties
      }
      onKeyDown={(event) => {
        // Excel's chord for "show the formulas, not the answers".
        if (event.key === "`" && (event.ctrlKey || event.metaKey)) {
          event.preventDefault();
          setShowFormulas((on) => !on);
        }
      }}
      onCopy={(event) => {
        if (inAField(event)) return;
        if (copyOut(event.clipboardData)) event.preventDefault();
      }}
      onCut={(event) => {
        if (inAField(event) || !editable || !selection) return;
        if (!copyOut(event.clipboardData)) return;
        event.preventDefault();
        const rows = rowsIn(selection);
        const columns = columnsIn(selection);
        event.clipboardData?.setData(MOVE_CLIPBOARD_TYPE, "1");
        cut.current = {
          from: { row: rows[0], column: columns[0] },
          rows: rows.length,
          columns: columns.length,
        };
        apply(clearCells(table, cellsIn(selection)));
      }}
      onPaste={(event) => {
        if (inAField(event)) return;
        if (pasteIn(event.clipboardData)) event.preventDefault();
      }}
    >
      <div className="table-panel__grid-anchor" data-block-controls={embeddedControls}>
      {/* The name box and the formula bar. The name box is where A1 stops
          being a convention somebody has to be told about, and the bar is
          where a cell's TEXT is always visible even when the grid is showing
          what it came to. Its placeholder is also the only place that says a
          formula begins with `=`. */}
      <div className="table-panel__bar" data-block-control-edge={embeddedControls && "before"}>
        <span
          className="table-panel__name mono"
          data-testid="table-panel-name"
          data-tip={
            selection
              ? isSingleCell(selection)
                ? "The selected cell, in A1 notation"
                : "What is selected, in A1 notation"
              : "No cell selected"
          }
        >
          {selection ? selectionLabel(selection) : "—"}
        </span>
        <span className="table-panel__fx" aria-hidden="true">
          fx
        </span>
        <input
          ref={barRef}
          className="table-panel__formula mono"
          aria-label="Cell contents"
          value={barValue}
          disabled={!editable || !active} title={!editable ? "This table is read-only." : !active ? "Select a cell first." : undefined}
          placeholder={
            !active
              ? "Select a cell"
              : language || automaticPython && !hasFormulas
                ? `Text, or = for a ${language ?? "python"} expression`
                : automaticPython
                  ? "Choose a formula language to calculate existing formulas"
                  : chooseFormulaLanguage ? "Text — formulas are off" : "Text — this table names no formula language"
          }
          onChange={(event) => {
            if (!active) return;
            if (editing && entryFrom === "bar") typed(event.target.value);
            else edit(active.row, active.column, event.target.value, "bar");
          }}
          onBlur={embeddedControls ? leaveField : stopEditing}
          onKeyDown={(event) => {
            if (!active) return;
            if (event.key.startsWith("Arrow") && pointKey(event)) {
              event.preventDefault();
              return;
            }
            if (event.key === "Enter") {
              event.preventDefault();
              commitAndMove(active, event.shiftKey ? -1 : 1, 0);
            } else if (
              event.key === "ArrowLeft" &&
              (event.currentTarget.selectionStart ?? 0) === 0 &&
              (event.currentTarget.selectionEnd ?? 0) === 0
            ) {
              event.preventDefault();
              commitAndMove(active, 0, -1);
            } else if (
              event.key === "ArrowRight" &&
              (event.currentTarget.selectionStart ?? draft.length) ===
                draft.length &&
              (event.currentTarget.selectionEnd ?? draft.length) ===
                draft.length
            ) {
              event.preventDefault();
              commitAndMove(active, 0, 1);
            } else if (event.key === "Escape") {
              event.preventDefault();
              setDraft(selectedRaw);
              setEditing(false);
            }
          }}
        />
        <FeatureSettings label="Table settings" owner={parent}>
          <label><UiCheckbox label="table prose wrapping" owner={parent} checked={fitProse}
            onCheckedChange={setFitProse} />Wrap to prose width</label>
        </FeatureSettings>
      </div>

      <div
        className="table-panel__scroll"
        data-testid="table-panel-scroll"
        // A remembered height wins over everything: it is what this person
        // decided this table is worth. Failing that, a table past nine rows
        // is pinned to nine and scrolls; a shorter one is left to be its own
        // height, because capping a four-row table would be furniture around
        // nothing.
        style={
          gridHeight === undefined
            ? undefined
            : { height: `${gridHeight}px`, maxHeight: "none" }
        }
      >
        <table
          ref={gridRef}
          style={laneRight || fitProse ? undefined : {
            width: `calc(${Array.from({ length: width }, (_, column) => columnWidth(column)).reduce((a, b) => a + b, 0)}px + var(--table-row-gutter-width, 2.6rem))`,
          }}
          className={`table-panel__grid${laneRight ? " table-panel__grid--laned" : ""}`}
        >
          <colgroup>
            {/* One declared width per column, so entering a cell does not
                resize the table — plus the row-number lane, and, when that
                lane is at the far right, a spacer that absorbs the slack.
                Without the spacer a full-width fixed layout would stretch the
                declared widths, which is the thing they exist to stop. */}
            <col className="table-panel__gutter-col" />
            {Array.from({ length: width }, (_, column) => (
              <col key={column} style={fitProse ? undefined : { width: `${columnWidth(column)}px` }} />
            ))}
            {laneRight && <col className="table-panel__spacer-col" />}
            {laneRight && <col className="table-panel__lane-col" />}
          </colgroup>
          <thead>
            <tr>
              <SelectAll onSelect={selectAll} />
              {Array.from({ length: width }, (_, column) => (
                <th
                  key={column}
                  scope="col"
                  className={`table-panel__head${
                    selection &&
                    containsCell(selection, selection.anchor.row, column)
                      ? " table-panel__head--active"
                      : ""
                  }${
                    selection?.kind === "columns" &&
                    columnsIn(selection).includes(column)
                      ? " table-panel__head--taken"
                      : ""
                  }`}
                  data-tip={`Column ${columnLabel(column)} — click to select it, drag for more, drag the edge to resize`}
                  onMouseDown={(event) => {
                    if (event.button === 2) return;
                    event.preventDefault();
                    dragging.current = "columns";
                    takeColumn(column, event.shiftKey);
                  }}
                  onMouseEnter={() => {
                    if (dragging.current === "columns")
                      extend(height - 1, column);
                  }}
                  onClick={(event) => takeColumn(column, event.shiftKey)}
                  onContextMenu={(event) =>
                    openMenu(event, 0, column, "column")
                  }
                >
                  {columnLabel(column)}
                  <Resizer
                    axis="column"
                    size={() => columnWidth(column)}
                    least={MIN_COLUMN_WIDTH}
                    onResize={(next) => widen(column, next)}
                    onTap={tapped(() => takeColumn(column, false))}
                    onFit={fitted(() => fitColumn(column))}
                  />
                </th>
              ))}
              {laneRight && <td className="table-panel__spacer" />}
              {laneRight && <SelectAll onSelect={selectAll} lane />}
            </tr>
          </thead>
          <tbody>
            {Array.from({ length: height }, (_, row) => {
              const isHeaderRow = header && row === 0;
              return (
                <tr
                  key={row}
                  // Per row rather than per cell: the cells read the measure
                  // from here, so one number governs a row and a row cannot
                  // end up two heights at once.
                  style={
                    {
                      "--table-row-height": fitProse
                        ? (size.heights?.[row] === undefined ? "auto" : `${size.heights[row]}px`)
                        : `${rowHeight(row)}px`,
                      "--table-cell-white-space":
                        size.heights?.[String(row)] === undefined ? "pre" : "pre-wrap",
                    } as React.CSSProperties
                  }
                >
                  {rowNumber(row)}
                  {Array.from({ length: width }, (_, column) => {
                    const label = cellLabel(column, row);
                    const value = cellAt(table, row, column), shown = shownAt(row, column);
                    const referenced = pointing && reference !== null && containsCell(reference, row, column);
                    return (
                      <td
                        key={column}
                        className={
                          (isHeaderRow ? "table-panel__names " : "") + (fill.includes(row, column) ? "table-fill-preview" : "")
                        }
                        data-fill-row={row} data-fill-column={column}
                        data-formula-reference={referenced ? referenceKind ?? undefined : undefined}
                        style={{ touchAction: pointing || (active?.row === row && active.column === column) ? "none" : "auto" }}
                        onPointerDown={event => startSweep(event, row, column)}
                        onPointerMove={moveSweep}
                        onPointerUp={finishSweep}
                        onPointerCancel={clearSweep}
                        onLostPointerCapture={clearSweep}
                        onClickCapture={event => {
                          if (event.target instanceof Element && event.target.closest(".table-panel__link")) return;
                          if ("pointerType" in event.nativeEvent && ["touch", "pen"].includes(String(event.nativeEvent.pointerType))) { event.preventDefault(); event.stopPropagation(); }
                        }}
                        onMouseEnter={() => fill.over(row, column)}
                        onContextMenu={(event) => openMenu(event, row, column)}
                      >
                        <TableCell
                          row={row}
                          column={column}
                          value={value}
                          shown={shown}
                          renderedText={value === shown && value && !value.trimStart().startsWith("=") ? renderCellText?.(value) : undefined}
                          problem={computed.errors[label]}
                          selected={
                            active?.row === row && active.column === column
                          }
                          within={
                            selection !== null &&
                            !isSingleCell(selection) &&
                            containsCell(selection, row, column)
                          }
                          stepping={
                            steppingAt?.row === row &&
                            steppingAt.column === column
                          }
                          read={steppingReads.has(label)}
                          pointedAt={referenced}
                          editing={
                            editing &&
                            active?.row === row &&
                            active.column === column
                          }
                          draft={draft}
                          editable={editable}
                          inputRef={inputRef}
                          selectedRef={selectedRef}
                          onDown={(event) => {
                            // A successful formula pick consumes the pointer press.
                            // A declined pick leaves the draft focused until click.
                            if (pointing) return;
                            dragging.current = "cells";
                            if (event.shiftKey) extend(row, column);
                            else select(row, column);
                          }}
                          onEnter={() => {
                            if (fill.dragging()) { fill.over(row, column); return; }
                            if (dragging.current === "cells")
                              extend(row, column);
                          }}
                          onSelect={(event) => {
                            if (pointTo(row, column)) return;
                            // Not a reference: the ordinary click it was, and
                            // the formula it interrupted ends here rather
                            // than through a blur that never came (the
                            // mousedown was swallowed to keep the input
                            // focused).
                            // The mousedown has already selected this cell
                            // — unless we were pointing, when it was
                            // swallowed to keep the input focused, and this
                            // click is the whole act.
                            // Doing it again is how a click stands on its own
                            // — a synthetic one, or a browser that sends no
                            // mousedown — and re-selecting the same cell
                            // costs nothing.
                            if (event.shiftKey) extend(row, column);
                            else select(row, column);
                          }}
                          onEdit={() => edit(row, column)}
                          onDraft={typed}
                          onCaretActivity={() => { preferredCaretX.current = null; }}
                          onPoint={pointKey}
                          onKeys={(event) =>
                            onSelectedKeyDown(event, { row, column })
                          }
                          onMove={(dRow, dColumn) =>
                            commitAndMove({ row, column }, dRow, dColumn)
                          }
                          onArrow={(dRow, dColumn, input) => arrowAndMove({ row, column }, dRow, dColumn, input)}
                          onDone={embeddedControls ? leaveField : stopEditing}
                          onCancel={() => setEditing(false)}
                        />
                        {editable && !editing && fill.at(row, column) && <TableFillHandle onStart={fill.start} onPointerStart={fill.startPointer} range={fill.preview ? selectionLabel(fill.preview) : undefined} />}
                        {/* Grid edges resize; a stationary press selects the cell. */}
                        <Resizer
                          axis="row"
                          size={() => rowHeight(row)}
                          least={MIN_ROW_HEIGHT}
                          onResize={(next) => heighten(row, next)}
                          onTap={
                            editable
                              ? tapped(() => select(row, column))
                              : undefined
                          }
                          onFit={fitted(() => fitRow(row))}
                        />
                        <Resizer
                          axis="column"
                          size={() => columnWidth(column)}
                          least={MIN_COLUMN_WIDTH}
                          onResize={(next) => widen(column, next)}
                          onTap={
                            editable
                              ? tapped(() => select(row, column))
                              : undefined
                          }
                          onFit={fitted(() => fitColumn(column))}
                        />
                      </td>
                    );
                  })}
                  {laneRight && <td className="table-panel__spacer" />}
                  {laneRight && rowNumber(row, true)}
                </tr>
              );
            })}
          </tbody>
        </table>
      </div>

      {menu && selection && (
        <ContextMenu
          x={menu.x}
          y={menu.y}
          className="table-menu"
          subject={`${rowsPhrase(selectedRows)}, ${columnsPhrase(selectedColumns)}`}
          items={tableMenuItems({
            rows: selectedRows,
            columns: selectedColumns,
            height,
            width,
          })}
          onPick={runMenu}
          onClose={() => setMenu(null)}
        />
      )}

      {/* Drag the bottom edge to give the table more of the document, or less.
          A dataset with two hundred rows and a dataset with four want very
          different amounts of room, and only the person reading it knows
          which one this is. */}
      {/* The drag starts from the height the grid actually HAS — the
          remembered one, or the nine rows it settled at — rather than from a
          measurement, so the first pixel of the drag does not jump. */}
      <HeightResizer
        height={gridHeight}
        onResize={(next) => resize({ ...size, height: next })}
      />

      {editable ? (
        <div className="table-panel__actions" role="toolbar" aria-label="Table" data-block-control-edge={embeddedControls && "after"}>
          <button
            type="button"
            className="btn btn-small"
            onClick={() => apply(insertTableRow(table, height))}
            data-tip="Add a row at the bottom"
          >
            + Row
          </button>
          <button
            type="button"
            className="btn btn-small"
            onClick={() => apply(insertTableColumn(table, width))}
            data-tip="Add a column at the right"
          >
            + Column
          </button>
          <button
            type="button"
            className="btn btn-small"
            disabled={!canRemoveRows}
            // The mouse goes down on this button before the cell's input
            // blurs. Committing here means the rows that are about to be
            // removed do not first get written back from a stale draft.
            onMouseDown={(event) => event.preventDefault()}
            onClick={() => {
              if (!selection) return;
              apply(removeRows(table, selectedRows));
              setSelection(null);
              setEditing(false);
            }}
            data-tip={!canRemoveRows ? "Select rows that can be removed while keeping the table valid." :
              !selection
                ? "Select a cell or a row number first"
                : !canRemoveRows
                  ? "That is every row — a table with none left is not a table"
                  : selectedRows.length === 1
                    ? `Remove row ${selectedRows[0] + 1}`
                    : `Remove rows ${selectedRows[0] + 1}–${
                        selectedRows[selectedRows.length - 1] + 1
                      }`
            }
          >
            {selectedRows.length > 1
              ? `− ${selectedRows.length} Rows`
              : "− Row"}
          </button>
          <button
            type="button"
            className="btn btn-small"
            disabled={!canRemoveColumns}
            onMouseDown={(event) => event.preventDefault()}
            onClick={() => {
              if (!selection) return;
              apply(removeColumns(table, selectedColumns));
              setSelection(null);
              setEditing(false);
            }}
            data-tip={!canRemoveColumns ? "Select columns that can be removed while keeping the table valid." :
              !selection
                ? "Select a cell or a column letter first"
                : !canRemoveColumns
                  ? "That is every column — a table with none left is not a table"
                  : selectedColumns.length === 1
                    ? `Remove column ${columnLabel(selectedColumns[0])}`
                    : `Remove columns ${columnLabel(selectedColumns[0])}–${columnLabel(
                        selectedColumns[selectedColumns.length - 1],
                      )}`
            }
          >
            {selectedColumns.length > 1
              ? `− ${selectedColumns.length} Columns`
              : "− Column"}
          </button>
          {formats !== undefined && <TableFormatControl owner={parent} table={table} selection={selection}
            draft={editing && active ? { ...active, value: draft } : null}
            sourceCurrent={sourceIsCurrent}
            onChange={(next, actor) => { const ok = apply(next, false, actor); if (ok) setEditing(false); return ok; }} />}
          {chooseFormulaLanguage && !declaredLanguage && <select aria-label="Formula language (session)" value={chosenLanguage} onChange={event => setChosenLanguage(event.target.value)} data-tip="Formula language for this grid session; CSV and Markdown keep their original syntax">
            <option value="auto">Python for new formulas</option>
            <option value="">Formulas off</option>
            <option value="python">python</option>
            {languages.filter(value => value !== "python").map(value => <option key={value} value={value}>{value}</option>)}
          </select>}
          {language && (
            <button
              type="button"
              className={`btn btn-small${showFormulas ? " btn-active" : ""}`}
              aria-pressed={showFormulas}
              onMouseDown={(event) => event.preventDefault()}
              onClick={() => setShowFormulas((on) => !on)}
              data-tip="Show the formulas instead of their values (Ctrl+`)"
            >
              Formulas
            </button>
          )}
          {language && hasFormulas && (
            <button
              type="button"
              className={`btn btn-small${debugging ? " btn-active" : ""}`}
              aria-pressed={debugging}
              onMouseDown={(event) => event.preventDefault()}
              onClick={() => setDebugging((on) => !on)}
              data-tip="Step through the formulas in the order they run"
            >
              Step
            </button>
          )}
          {language && (
            <span
              className="table-panel__lang muted"
              data-tip={`Formulas are ${language}`}
            >
              {language}
            </span>
          )}
          {/* The number that reports the size is the number you edit to
              change it. Pressing "+ Row" eleven times to get a 12-row table
              is how somebody ends up typing the CSV by hand instead. */}
          <button
            type="button"
            className="table-panel__size muted"
            aria-haspopup="dialog"
            aria-expanded={sizing}
            onMouseDown={(event) => event.preventDefault()}
            onClick={() => setSizing((on) => !on)}
            data-tip="Set how many rows and columns this table has"
          >
            {height} × {width}
          </button>
        </div>
      ) : readOnlyMessage && <p className="table-panel__readonly muted">{readOnlyMessage}</p>}

      </div>

      {sizing && editable && (
        <TableSizeDialog
          owner={parent}
          rows={height}
          columns={width}
          filledRows={filledSize(table).rows}
          filledColumns={filledSize(table).columns}
          sourceCurrent={sourceIsCurrent}
          onCancel={() => setSizing(false)}
          onApply={(rows, columns, actor) => {
            if (!apply(resizeTable(table, rows, columns), true, actor)) return false;
            setSizing(false);
            // The old selection may name a cell that is no longer there.
            setSelection(null);
            setEditing(false);
            return true;
          }}
        />
      )}

      {/* Stepping through the formulas: which cell went when, and what it read
          when its turn came. The order is the host's contribution and the part
          a person cannot see by looking at the grid. */}
      {debugging && language && (
        <FormulaDebugger
          trace={formulaApi.traceFormulas}
          owner={parent}
          language={language}
          rows={table.rows}
          revision={source}
          onStep={onStep}
          onClose={() => setDebugging(false)}
        />
      )}

      {selectedProblem && (
        <p className="table-panel__note table-panel__note--bad" role="status">
          {active && cellLabel(active.column, active.row)}: {selectedProblem}
        </p>
      )}
      {computation === "pending" && <p className="table-panel__note muted">Formula values or notes may be from previous source; current calculation is pending.</p>}
      {operationError && <p className="table-panel__note table-panel__note--bad" role="alert">{operationError}</p>}
      {formulaNote && (
        <p className="table-panel__note muted" role="status">
          {formulaNote}
        </p>
      )}
    </div>
  );
}

</storycode:copy>
<a id="f-38d5395d7736-inAField"></a>
### `inAField`

Whether a clipboard event happened inside a text field.
The clipboard belongs to whatever has focus. An open cell and the formula
bar are both inputs, and copying the characters you selected inside one is
both what the browser already does and what was meant — a grid that
answered "here is the whole cell instead" would be taking the clipboard off
the person using it.

<storycode:copy id="f-38d5395d7736-inAField">
/**
 * Whether a clipboard event happened inside a text field.
 *
 * The clipboard belongs to whatever has focus. An open cell and the formula
 * bar are both inputs, and copying the characters you selected inside one is
 * both what the browser already does and what was meant — a grid that
 * answered "here is the whole cell instead" would be taking the clipboard off
 * the person using it.
 */
function inAField(event: React.ClipboardEvent): boolean {
  const target = event.target as HTMLElement | null;
  return target?.closest?.("input, textarea") != null;
}
</storycode:copy>

### Assemble `apps/web/src/components/TablePanel.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/components/TablePanel.tsx"><storycode:paste select="#f-38d5395d7736-TableLayout"/><storycode:paste select="#f-38d5395d7736-TablePanelProps"/><storycode:paste select="#f-38d5395d7736-times"/><storycode:paste select="#f-38d5395d7736-MIN_COLUMN_WIDTH"/><storycode:paste select="#f-38d5395d7736-MIN_ROW_HEIGHT"/><storycode:paste select="#f-38d5395d7736-MAX_COLUMN_WIDTH"/><storycode:paste select="#f-38d5395d7736-FIT_BORDER"/><storycode:paste select="#f-38d5395d7736-FIT_ANTI_CLIP"/><storycode:paste select="#f-38d5395d7736-ROW_HEIGHT"/><storycode:paste select="#f-38d5395d7736-HEAD_HEIGHT"/><storycode:paste select="#f-38d5395d7736-VISIBLE_ROWS"/><storycode:paste select="#f-38d5395d7736-MOVE_CLIPBOARD_TYPE"/><storycode:paste select="#f-38d5395d7736-clampTo"/><storycode:paste select="#f-38d5395d7736-TablePanel"/><storycode:paste select="#f-38d5395d7736-inAField"/></storycode:file>

</storycode:doc>
