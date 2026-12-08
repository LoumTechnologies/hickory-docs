<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/components/ComparisonEditor.test.tsx

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-3e23ac42e4a1"></a>
## `apps/web/src/components/ComparisonEditor.test.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Explicit UI action dispatch checks scope, state, policy and retries](../../../../../guarantees/agent/ui-action-dispatch/contract.md), [Comparison edit permissions do not establish replay evidence](../../../../../guarantees/literate-projects/comparison-permissions-and-evidence-are-independent/contract.md).

<a id="f-3e23ac42e4a1-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-3e23ac42e4a1-expression_statement">
import { UiActions } from "../lib/uiActions";
import { UiActionContext } from "../lib/uiActionBridge";
import { afterEach, expect, it, vi } from "vitest";
import { act, cleanup, fireEvent, render, screen } from "@testing-library/react";
import { useState } from "react";
import { undo, redo } from "@codemirror/commands";
import { EditorView } from "@codemirror/view";
import { ComparisonEditor } from "./ComparisonEditor";
import type { ComparisonModel } from "../lib/projectComparison";
afterEach(cleanup);

</storycode:copy>
<a id="f-3e23ac42e4a1-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-3e23ac42e4a1-expression_statement-2">
// Guarantee: docs/guarantees/literate-projects/comparison-permissions-and-evidence-are-independent.md
it("switches layouts, exposes independent permissions and invalidates a verified proposal on typing", () => {
  const model: ComparisonModel = { sources: [
    { id: "a", label: "Old project", kind: "git", text: "old\n" },
    { id: "b", label: "New proposal", kind: "authored", target: "app.ts", text: "new\n" },
  ], old: "a", new: "b", policy: "new", evidence: "verified" };
  const change = vi.fn();
  render(<ComparisonEditor path="app.ts" model={model} onChange={change} />);
  expect((screen.getByLabelText("Comparison layout") as HTMLSelectElement).value).toBe("side-by-side");
  const editors = document.querySelectorAll<HTMLElement>(".cm-editor");
  expect(editors).toHaveLength(2);
  expect(editors[0].querySelector(".cm-content")?.getAttribute("contenteditable")).toBe("false");
  expect(editors[1].querySelector(".cm-content")?.getAttribute("contenteditable")).toBe("true");
  EditorView.findFromDOM(editors[1])!.dispatch({ changes: { from: 0, to: 3, insert: "edited" } });
  expect(change.mock.lastCall?.[0].evidence).toBe("unverified");
  expect(change.mock.lastCall?.[0].sources[0].text).toBe("old\n");
  expect(change.mock.lastCall?.[0].sources[1].text).toBe("edited\n");
});

</storycode:copy>
<a id="f-3e23ac42e4a1-expression_statement-3"></a>
### `expression_statement`

<storycode:copy id="f-3e23ac42e4a1-expression_statement-3">
it("an immutable reading forks without a save path or execution action", () => {
  const model: ComparisonModel = { sources: [
    { id: "a", label: "Old", kind: "git", text: "old" },
    { id: "b", label: "New", kind: "git", text: "new" },
  ], old: "a", new: "b", policy: "neither", evidence: "verified" };
  const change = vi.fn();
  render(<ComparisonEditor path="app.ts" model={model} onChange={change} allowFork />);
  fireEvent.click(screen.getByText("Fork editable comparison"));
  expect(change.mock.lastCall?.[0].sources.every((s: {kind: string}) => s.kind === "authored")).toBe(true);
  expect(change.mock.lastCall?.[0].evidence).toBe("unverified");
  expect(screen.queryByText("Run")).toBeNull();
});


</storycode:copy>
<a id="f-3e23ac42e4a1-expression_statement-4"></a>
### `expression_statement`

<storycode:copy id="f-3e23ac42e4a1-expression_statement-4">
it("highlights changed lines on both sides by default without inserting historical rows", () => {
  const model: ComparisonModel = { sources: [
    { id: "old", label: "Before", kind: "git", text: "same\nremoved\nend\n" },
    { id: "new", label: "After", kind: "authored", target: "app.py", text: "same\nadded\nend\n" },
  ], old: "old", new: "new", policy: "new", evidence: "unverified" };
  const mounted = render(<ComparisonEditor path="app.py" model={model} onChange={vi.fn()} />);
  const panes = mounted.container.querySelectorAll(".comparison-side");
  expect(panes[0].querySelector(".comparison-deleted")?.textContent).toBe("removed");
  expect(panes[1].querySelector(".comparison-added")?.textContent).toBe("added");
  expect(mounted.container.querySelectorAll(".comparison-added, .comparison-deleted")).toHaveLength(2);
  expect(mounted.container.querySelector(".comparison-deletion")).toBeNull();
  const next = EditorView.findFromDOM(panes[1].querySelector<HTMLElement>(".cm-editor")!)!;
  next.dispatch({ changes: { from: 5, to: 10, insert: "removed" } });
  expect(panes[1].querySelector(".comparison-added")).toBeNull();
  fireEvent.change(screen.getByLabelText("Comparison layout"), { target: { value: "inline" } });
  expect(mounted.container.querySelectorAll(".comparison-side")).toHaveLength(1);
  expect(mounted.container.querySelector(".comparison-deletion")).not.toBeNull();
});

</storycode:copy>
<a id="f-3e23ac42e4a1-expression_statement-5"></a>
### `expression_statement`

<storycode:copy id="f-3e23ac42e4a1-expression_statement-5">
// Guarantee: docs/guarantees/agent/ui-action-dispatch.md
it("discloses compact choices, guards live draft edits, and keeps evidence unverified", async () => {
  const registry = new UiActions({ workspace: "p", window: "w" }, () => true, async () => {});
  const model: ComparisonModel = { sources: [
    { id: "old", label: "Old", kind: "git", text: "PRIVATE OLD" },
    { id: "new", label: "New", kind: "authored", target: "app.py", text: "PRIVATE NEW" },
  ], old: "old", new: "new", policy: "new", evidence: "verified" };
  const change = vi.fn();
  render(<UiActionContext.Provider value={registry}><ComparisonEditor path="app.py" model={model} onChange={change} compact /></UiActionContext.Provider>);
  const actions = () => registry.groups().groups.flatMap(g => registry.observe(g).actions);
  expect(actions().some(a => a.label === "Set comparison layout")).toBe(false);
  expect(JSON.stringify(actions())).not.toContain("PRIVATE NEW");
  let id = 0;
  const run = async (action: ReturnType<typeof actions>[number], args = {}) => { let result: unknown; await act(async () => { result = await registry.act(registry.scope, { id: "python:turn", kind: "agent" }, { handle: action.handle, arguments: args, request_id: String(++id) }); }); return result; };
  await run(actions().find(a => a.label === "Set Patch options visibility")!, { open: true });
  expect(actions().some(a => a.label === "Set comparison layout")).toBe(true);
  const write = actions().find(a => a.label === "Replace comparison draft range" && a.enabled)!;
  expect(await run(write, { from: 0, to: 7, text: "Changed" })).toMatchObject({ status: "result", outcome: { status: "completed", value: { saved: false, approved: false, verified: false } } });
  expect(change.mock.lastCall?.[0].sources[1].text).toBe("Changed NEW");
  expect(change.mock.lastCall?.[0].evidence).toBe("unverified");
  expect(await run(write, { from: 0, to: 7, text: "Replay!" })).toMatchObject({ status: "stale" });
  const immutable = actions().find(a => a.label === "Replace comparison draft range" && !a.enabled)!;
  expect(await run(immutable, { from: 0, to: 1, text: "x" })).toMatchObject({ status: "disabled" });
  const layout = actions().find(a => a.label === "Set comparison layout")!;
  await run(actions().find(a => a.label === "Set Patch options visibility")!, { open: false });
  expect(await run(layout, { layout: "patch" })).toMatchObject({ status: "unavailable" });
});
</storycode:copy>

### Retain existing and pasted line endings through draft edits

Exercise the mounted comparison with a controlled owner that echoes each
draft update, as the patch editor does. The native input handler uses the
displayed offsets after a CRLF line containing an emoji. The owner receives
the exact text on the edit, Undo and Redo, while the original stays intact.
A second test switches to a different draft with the same label and path to
check that old Undo commands cannot write into the replacement.

<storycode:copy id="f-3e23ac42e4a1-authored-input">

it("retains authored endings through pairing, paste and comparison history", () => {
  const original = '# 🙂\r\nbook\r\n';
  const changes = vi.fn();
  function ControlledComparison() {
    const [model, change] = useState<ComparisonModel>({ sources: [
      { id: "old", label: "Original", kind: "git", text: original },
      { id: "new", label: "Draft", kind: "authored", target: "book.py", text: original },
    ], old: "old", new: "new", policy: "new", evidence: "verified" });
    return <ComparisonEditor path="book.py" model={model} onChange={next => {
      changes(next);
      change(next);
    }} />;
  }
  const mounted = render(<ControlledComparison />);
  const editors = mounted.container.querySelectorAll<HTMLElement>(".cm-editor");
  const draft = EditorView.findFromDOM(editors[1])!;
  expect(mounted.container.querySelector(".comparison-added")).toBeNull();
  const at = draft.state.doc.line(2).to;
  draft.dispatch({ selection: { anchor: at } });
  act(() => {
    expect(draft.state.facet(EditorView.inputHandler).some(handler =>
      handler(draft, at, at, "(", () => draft.state.update({
        changes: { from: at, insert: "(" }, userEvent: "input.type",
      })))).toBe(true);
  });
  expect(draft.state.selection.main.head).toBe(at + 1);
  const draftText = () => changes.mock.lastCall?.[0].sources[1].text;
  expect(draftText()).toBe('# 🙂\r\nbook()\r\n');
  expect(changes.mock.lastCall?.[0].evidence).toBe("unverified");

  fireEvent.paste(draft.contentDOM, { clipboardData: { getData: () => "1,\n2\r\n" } });
  expect(draftText()).toBe('# 🙂\r\nbook(1,\n2\r\n)\r\n');
  act(() => { expect(undo(draft)).toBe(true); });
  expect(draftText()).toBe('# 🙂\r\nbook()\r\n');
  act(() => { expect(undo(draft)).toBe(true); });
  expect(draftText()).toBe(original);
  act(() => { expect(redo(draft)).toBe(true); });
  act(() => { expect(redo(draft)).toBe(true); });
  expect(draftText()).toBe('# 🙂\r\nbook(1,\n2\r\n)\r\n');
  expect(changes.mock.lastCall?.[0].sources[0].text).toBe(original);
});

it("does not carry undo across comparison sources with the same display name", () => {
  const model: ComparisonModel = { sources: [
    { id: "old", label: "Before", kind: "git", text: "old\r\n" },
    { id: "first", label: "Draft", kind: "authored", target: "app.py", text: "first\r\n" },
    { id: "second", label: "Draft", kind: "authored", target: "app.py", text: "second\r\n" },
  ], old: "old", new: "first", policy: "new", evidence: "verified" };
  const change = vi.fn();
  const mounted = render(<ComparisonEditor path="app.py" model={model} onChange={change} />);
  const draft = () => EditorView.findFromDOM(mounted.container.querySelectorAll<HTMLElement>(".cm-editor")[1])!;
  draft().dispatch({ changes: { from: 0, insert: "#" } });
  mounted.rerender(<ComparisonEditor path="app.py" model={{ ...model, new: "second" }} onChange={change} />);
  expect(draft().state.doc.toString()).toBe("second\n");
  expect(undo(draft())).toBe(false);
  expect(change).toHaveBeenCalledTimes(1);
});
</storycode:copy>

### Restore a removed line from the inline comparison

Open the gutter preview and restore a line with a different ending from
its neighbors. The added text must keep its historical ending and appear at
the correct location after a CRLF line.

<storycode:copy id="f-3e23ac42e4a1-authored-restore">

it("restores the captured line and its own ending into an inline draft", async () => {
  const before = 'first\r\nremoved\nlast\r\n';
  const model: ComparisonModel = { sources: [
    { id: "old", label: "Before", kind: "git", text: before },
    { id: "new", label: "Draft", kind: "authored", target: "app.py", text: 'first\r\nlast\r\n' },
  ], old: "old", new: "new", policy: "new", evidence: "unverified" };
  const change = vi.fn();
  const mounted = render(<ComparisonEditor path="app.py" model={model} onChange={change} />);
  fireEvent.change(screen.getByLabelText("Comparison layout"), { target: { value: "inline" } });
  expect(mounted.container.querySelector(".comparison-added")).toBeNull();
  fireEvent.click(screen.getByRole("button", { name: "Show 1 removed line" }));
  fireEvent.click(await screen.findByRole("button", { name: "Restore these lines" }));
  expect(change.mock.lastCall?.[0].sources[1].text).toBe(before);
});
</storycode:copy>

### Assemble `apps/web/src/components/ComparisonEditor.test.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/components/ComparisonEditor.test.tsx"><storycode:paste select="#f-3e23ac42e4a1-expression_statement"/><storycode:paste select="#f-3e23ac42e4a1-expression_statement-2"/><storycode:paste select="#f-3e23ac42e4a1-expression_statement-3"/><storycode:paste select="#f-3e23ac42e4a1-expression_statement-4"/><storycode:paste select="#f-3e23ac42e4a1-expression_statement-5"/><storycode:paste select="#f-3e23ac42e4a1-authored-input"/><storycode:paste select="#f-3e23ac42e4a1-authored-restore"/></storycode:file>

</storycode:doc>
