<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/components/useTableLayout.ts

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-bea578e4e366"></a>
## `apps/web/src/components/useTableLayout.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

<a id="f-bea578e4e366-useTableLayout"></a>
### `useTableLayout`

Observe the grid and its scroll box so a viewport resize is capped by the actual
height of the header, data rows and any horizontal scrollbar. Prose wrapping,
row-height edits and source changes can change the bound while the grid is open.

<storycode:copy id="f-bea578e4e366-useTableLayout">
import { useLayoutEffect, useRef, useState } from "react";
import type { TableLayout } from "./TablePanel";

/** Responsive prose tables become a fixed grid when a column is resized. */
export function useTableLayout(
  initial: TableLayout | undefined,
  onLayout: ((next: TableLayout) => void) | undefined,
  defaultFit: boolean,
  source: string,
) {
  const gridRef = useRef<HTMLTableElement | null>(null);
  const [contentHeight, setContentHeight] = useState(0);
  const [size, setSize] = useState<TableLayout>(() => initial ?? {});
  const fitProse = size.fitProse ?? (defaultFit && !Object.keys(size.widths ?? {}).length);
  const [measured, setMeasured] = useState<{ widths: Record<string, number>; heights: Record<string, number> }>({ widths: {}, heights: {} });
  const read = () => {
    const widths: Record<string, number> = {}, heights: Record<string, number> = {};
    for (const [index, cell] of Array.from(gridRef.current?.querySelectorAll<HTMLElement>("thead .table-panel__head") ?? []).entries()) {
      const width = cell.getBoundingClientRect().width;
      if (width > 0) widths[index] = width;
    }
    for (const [index, row] of Array.from(gridRef.current?.tBodies[0]?.rows ?? []).entries()) {
      const height = row.getBoundingClientRect().height;
      if (height > 0) heights[index] = Math.ceil(height);
    }
    return { widths, heights };
  };
  useLayoutEffect(() => {
    const grid = gridRef.current, scroller = grid?.parentElement;
    if (!grid || !scroller) return;
    const measure = () => {
      const scrollbar = scroller.offsetHeight - scroller.clientHeight;
      setContentHeight(grid.offsetHeight > 0 ? grid.offsetHeight + scrollbar : 0);
      if (fitProse) {
        const next = read();
        setMeasured(previous => JSON.stringify(previous) === JSON.stringify(next) ? previous : next);
      }
    };
    measure();
    const observer = new ResizeObserver(measure);
    observer.observe(grid);
    observer.observe(scroller);
    return () => observer.disconnect();
  }, [fitProse, source]);
  const resize = (next: TableLayout) => { setSize(next); onLayout?.(next); };
  const fixed = (): TableLayout => fitProse
    ? { ...size, ...read(), fitProse: false }
    : size;
  const columnWidth = (column: number) => fitProse
    ? (gridRef.current?.querySelectorAll("thead .table-panel__head")[column]?.getBoundingClientRect().width || measured.widths[column] || 104)
    : size.widths?.[column] ?? 104;
  const rowHeight = (row: number) => fitProse
    ? (gridRef.current?.tBodies[0]?.rows[row]?.getBoundingClientRect().height || measured.heights[row] || 24)
    : size.heights?.[row] ?? 24;
  const widen = (column: number, to: number) => {
    const next = fixed();
    resize({ ...next, widths: { ...next.widths, [column]: to } });
  };
  const heighten = (row: number, to: number) =>
    resize({ ...size, heights: { ...size.heights, [row]: to } });
  const setFitProse = (enabled: boolean) => {
    const next = enabled ? { ...size, fitProse: true } : { ...fixed(), fitProse: false };
    if (enabled) delete next.heights;
    resize(next);
  };
  return { gridRef, contentHeight, size, resize, fitProse, setFitProse, columnWidth, rowHeight, widen, heighten };
}
</storycode:copy>

### Assemble `apps/web/src/components/useTableLayout.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/components/useTableLayout.ts"><storycode:paste select="#f-bea578e4e366-useTableLayout"/></storycode:file>

</storycode:doc>
