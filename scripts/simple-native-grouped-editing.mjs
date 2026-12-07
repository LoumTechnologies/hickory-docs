import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { expect } from "../apps/web/node_modules/@playwright/test/index.mjs";

export const groupedFile = "grouped.txt";
export const groupedSource = "pq🙂xy\r\ns\r\nuvwx\n";

export async function verifyDesktopGroupedEditing({ page, source, bridgeName, focus, key }) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const open = page.locator("[aria-label=Files]").getByTitle(groupedFile, { exact: true });
  await expect(open).toBeVisible({ timeout: 25000 });
  await page.evaluate(async name => {
    const bridge = await window[name];
    const trace = window.desktopGroupedEditing = { views: [], batches: [], singles: [] };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceBatchEdited.connect((id, revision, edits) => trace.batches.push({ id, revision, edits }));
    bridge.sourceEdited.connect((id, revision) => trace.singles.push({ id, revision }));
  }, bridgeName);
  await open.click();
  await expect(page.getByRole("tab", { name: /grouped\.txt/ })).toHaveAttribute("aria-selected", "true");
  await expect(pane).toBeVisible({ timeout: 25000 });
  const bounds = await pane.boundingBox();
  assert.ok(bounds);
  await focus(bounds);
  const trace = () => page.evaluate(() => window.desktopGroupedEditing);
  let id;
  await expect.poll(async () => {
    id = (await trace()).views.at(-1)?.id;
    return !!id;
  }, { message: "The native fixture publishes its viewport", timeout: 15000 }).toBe(true);
  let revision = 0;

  async function menu(group, action) {
    await page.locator("nav").getByText(group, { exact: true }).click();
    await page.getByRole("button", { name: action, exact: true }).click();
  }

  async function selection(anchor, caret, ordered = false) {
    await expect.poll(async () => {
      const view = (await trace()).views.findLast(view => view.id === id);
      if (!view || view.revision !== revision) return null;
      return ordered ? [Math.min(view.anchor, view.caret), Math.max(view.anchor, view.caret)] : [view.anchor, view.caret];
    }, { message: "The native source selection is exact" }).toEqual([anchor, caret]);
  }

  async function reveal(anchor, caret = anchor) {
    assert.equal(await page.evaluate(({ bridgeName, id, revision, anchor, caret }) =>
      new Promise(async resolve => (await window[bridgeName]).revealPane(id, revision, anchor, caret, "", resolve)),
    { bridgeName, id, revision, anchor, caret }), true);
    await selection(anchor, caret);
  }

  async function batch(expected) {
    await expect.poll(async () =>
      (await trace()).batches.find(batch => batch.id === id && batch.revision === revision)?.edits ?? null,
    { message: "One guarded native batch contains the exact source edits" }).toEqual(expected);
    revision++;
  }

  const edit = (start, end, text) => ({ start, end, text });
  const short = groupedSource.indexOf("s\r\n");
  const last = groupedSource.indexOf("uvwx");
  const rectangle = [edit(2, 4, "z"), edit(short + 1, short + 1, "z"), edit(last + 3, last + 4, "z")];
  const restoreRectangle = [edit(2, 3, "🙂"), edit(short, short + 1, ""), edit(last + 3, last + 4, "x")];

  await reveal(4, last + 3);
  await menu("Edit", "Column selection");
  await selection(last + 3, last + 4, true);
  await key("z");
  await batch(rectangle);
  await key("undo");
  await batch(restoreRectangle);
  await selection(last + 3, last + 4, true);
  await key("redo");
  await batch(rectangle);
  await selection(last + 4, last + 4);
  await key("undo");
  await batch(restoreRectangle);

  await key("escape");
  await reveal(4);
  await menu("Edit", "Add cursor below");
  await selection(short + 1, short + 1);
  await menu("Edit", "Add cursor below");
  await selection(last + 4, last + 4);
  await key("q");
  await batch([edit(4, 4, "q"), edit(short + 1, short + 1, "q"), edit(last + 4, last + 4, "q")]);
  await key("undo");
  await batch([edit(4, 5, ""), edit(short + 2, short + 3, ""), edit(last + 6, last + 7, "")]);

  await key("escape");
  await reveal(last + 3);
  await menu("Edit", "Add cursor above");
  await selection(short + 1, short + 1);
  await menu("Edit", "Add cursor above");
  await selection(2, 2);
  await key("r");
  await batch([edit(2, 2, "r"), edit(short + 1, short + 1, "r"), edit(last + 3, last + 3, "r")]);
  await selection(3, 3);

  const reading = await trace();
  assert.equal(reading.batches.filter(batch => batch.id === id).length, revision);
  assert.deepEqual(reading.singles.filter(edit => edit.id === id), []);
  assert.deepEqual(await pane.boundingBox(), bounds);
  assert.deepEqual(await readFile(source), Buffer.from(groupedSource));
  await menu("File", "Save");
  await expect.poll(() => readFile(source, "utf8"), { message: "The guarded save preserves mixed source endings" })
    .toBe("pqr🙂xy\r\nsr\r\nuvwrx\n");
  return { ranges: rectangle, undo: restoreRectangle, batches: revision, primary: [3, 3], bounds };
}
