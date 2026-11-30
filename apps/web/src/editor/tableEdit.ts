import type { RenderedSlot } from "./rendered";
import type { SlotContext } from "../elements/types";
import { structureOf } from "./wysiwyg";
import { tableOpeningWithFormats } from "../lib/tableFormats";

/** Commit data and presentation together, so undo cannot separate them. */
export function replaceTable(slot: RenderedSlot, cx: SlotContext, csv: string, formats: string, agent = false): void {
  const view = cx.view;
  if (!view) return;
  const block = structureOf(view.state).blocks.find(b => b.from === slot.at && b.name === "table");
  if (!block) return;
  const opening = view.state.doc.sliceString(block.from, block.contentFrom);
  const next = tableOpeningWithFormats(opening, formats);
  const prefix = view.state.doc.sliceString(block.contentFrom, block.contentTo).match(/^\r?\n/)?.[0] ?? "";
  const body = prefix + (csv.endsWith("\n") ? csv : `${csv}\n`);
  view.dispatch({ changes: [
    { from: block.from, to: block.contentFrom, insert: next },
    { from: block.contentFrom, to: block.contentTo, insert: body },
  ], userEvent: agent ? "input.uiAgentTable" : "input.table" });
}
