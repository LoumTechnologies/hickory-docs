<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Find And Replace Is Exhaustive, And Refuses What It Would Undo

For: Authors finding and replacing project text without missing results.

Given a pattern, when the folder is searched for it, then **every** match is
reported, in path order, or the answer says it stopped and why; and when those
matches are replaced, then exactly the matches that were shown are rewritten,
except in files a document generates, which are refused by name.

The Files pane exposes one magnifying-glass control. Query, replacement and match
options open in a modal; opening or closing it does not reflow the file list.
This supersedes the retained inline presentation detail below, while keeping
per-file refusal and source-identity checks authoritative.

The existing requirement is retained. Its original detail is below; implementation evidence has not been renewed merely by reorganizing it.

## Read the detailed requirements

- [Requirements 1](requirements/01.md)


Earlier wording and all later notes remain in [the preserved original](../../../support/files/docs/guarantees/search/find-and-replace-is-exhaustive.md.md). The paragraph ledger records their exact ranges and dispositions.

Requirement decision: Retain the existing requirement without inferring new intent. Separate evidence history and retain follow-up paragraphs for review; no new implementation verification is claimed.

Implementation review: not verified. Executed checks and human judgment are recorded separately. Source and test changes stale earlier evidence.


## Read the retained requirement detail

- [Requirement detail](requirements/01.md)
<storycode:include file="requirements/01.md" />

## Implementation

<a id="output-3bdafe22f219"></a>
## `apps/web/src/lib/revealLine.test.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Find And Replace Is Exhaustive, And Refuses What It Would Undo](contract.md).

<a id="f-3bdafe22f219-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-3bdafe22f219-expression_statement">
import { afterEach, describe, expect, it, vi } from "vitest";
import { afterSourceTabActivation, claimReveal,claimRevealPosition,onOpenLocation,openCapturedLocation, onRevealLine, resetReveals, revealLine } from "./revealLine";

afterEach(() => {
  resetReveals();
});

</storycode:copy>
<a id="f-3bdafe22f219-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-3bdafe22f219-expression_statement-2">
describe("asking for a file at a line", () => {
  it("remembers the request for a pane that does not exist yet", () => {
    // A find hit opens a file; the editor for it is built a tick or two
    // later. An event alone would be shouted into an empty room.
    revealLine("src/main.rs", 42);
    expect(claimReveal("src/main.rs")).toBe(42);
  });

  it("is consumed by the first claim, so it does not fire twice", () => {
    // Re-answering on the next re-render would fight the reader for the
    // cursor.
    revealLine("a.txt", 3);
    expect(claimReveal("a.txt")).toBe(3);
    expect(claimReveal("a.txt")).toBeNull();
  });

  it("keeps the newest request for a file, because that is the one clicked", () => {
    revealLine("a.txt", 3);
    revealLine("a.txt", 90);
    expect(claimReveal("a.txt")).toBe(90);
  });

  it("answers nothing for a file nobody asked about", () => {
    expect(claimReveal("never.txt")).toBeNull();
  });

  it("clamps a line number that could not be scrolled to", () => {
    revealLine("a.txt", 0);
    expect(claimReveal("a.txt")).toBe(1);
    revealLine("b.txt", -5);
    expect(claimReveal("b.txt")).toBe(1);
  });

  it("tells listeners which path was asked for", () => {
    const heard = vi.fn();
    const off = onRevealLine(heard);
    revealLine("src/lib.rs", 7);
    expect(heard).toHaveBeenCalledWith("src/lib.rs");
    off();
    revealLine("src/lib.rs", 8);
    expect(heard).toHaveBeenCalledTimes(1);
  });
});
</storycode:copy>

### Deferred editor position

The destination may be selected while its editor still loads. Leaving that
tab retires the queued position even if the same source and tab return.
A fresh request can still reveal the exact UTF-16 column.

<storycode:copy id="source-tab-activation-witness">
it("retires a queued position when the destination tab loses focus before its editor mounts", () => {
  const origin = {tab: {kind: "file", target: "caller.py"}};
  const target = {kind: "generated", target: "target.py", docId: "owner"};
  let focus = origin;
  const source = "heading\n😀result";
  const request = () => afterSourceTabActivation(target, () => focus, () => true,
    current => revealLine(target.target, 2, 2, {source, current}));
  const first = request();
  expect(first()).toBe(false);
  expect(claimRevealPosition(target.target, source)).toBeNull();
  focus = {tab: target};
  expect(first()).toBe(true);
  focus = origin;
  focus = {tab: target};
  expect(claimRevealPosition(target.target, source)).toBeNull();
  expect(first()).toBe(true);
  expect(claimRevealPosition(target.target, source)).toBeNull();

  expect(request()()).toBe(true);
  expect(claimRevealPosition(target.target, source)).toEqual({line: 2, character: 2});
  expect(claimRevealPosition(target.target, source)).toBeNull();
});

it("retires the handoff when a different generated owner is selected first", () => {
  const target = {kind: "generated", target: "same.py", docId: "owner"};
  let focus = {tab: {kind: "file", target: "caller.py", docId: ""}};
  const deliver = vi.fn();
  const poll = afterSourceTabActivation(target, () => focus, () => true, deliver);
  focus = {tab: {...target, docId: "another-owner"}};
  expect(poll()).toBe(true);
  focus = {tab: target};
  expect(poll()).toBe(true);
  expect(deliver).not.toHaveBeenCalled();
});
</storycode:copy>

### Assemble `apps/web/src/lib/revealLine.test.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/lib/revealLine.test.ts"><storycode:paste select="#f-3bdafe22f219-expression_statement"/><storycode:paste select="#f-3bdafe22f219-expression_statement-2"/><storycode:paste select="#source-tab-activation-witness"/>

it("retains captured source and interaction authority until the final position claim",()=>{
 let current=true;revealLine("a.py",2,0,{source:"a\nb",current:()=>current});current=false;expect(claimRevealPosition("a.py","a\nb")).toBeNull();
 current=true;revealLine("a.py",2,0,{source:"a\nb",current:()=>current});expect(claimRevealPosition("a.py","changed")).toBeNull();
 revealLine("a.py",2,0,{source:"a\nb",current:()=>current});expect(claimReveal("a.py")).toBeNull();
 revealLine("a.py",2,0,{source:"a\nb",current:()=>current});expect(claimRevealPosition("a.py","a\nb")).toEqual({line:2,character:0});expect(claimRevealPosition("a.py","a\nb")).toBeNull();
});

it("leaves a guarded position for its active editor and waits for the caret to move", () => {
  const active = document.createElement("div"), other = document.createElement("div");
  let acknowledged = false;
  revealLine("a.py", 1, 1, {
    source: "ab", current: () => true, accepts: editor => editor === active,
    selectionEnd: {line: 1, character: 2},
    onRevealed: () => { acknowledged = true; },
  });
  expect(claimRevealPosition("a.py", "ab", other)).toBeNull();
  const request = claimRevealPosition("a.py", "ab", active);
  expect(request).toMatchObject({line: 1, character: 1, selectionEnd: {line: 1, character: 2}});
  expect(acknowledged).toBe(false);
  request?.onRevealed?.();
  expect(acknowledged).toBe(true);
  expect(claimRevealPosition("a.py", "ab", active)).toBeNull();
});
it("never turns an unknown captured mapping identity into a precise source position",()=>{
 const heard=vi.fn(),off=onOpenLocation(heard,true),current=()=>true;openCapturedLocation("helpers.py",99,null,current);expect(heard).toHaveBeenCalledWith(expect.objectContaining({path:"helpers.py",line:99,capture:expect.objectContaining({hash:null,current,positionKnown:true})}));openCapturedLocation("helpers.py",null,"a".repeat(64),current);expect(heard).toHaveBeenLastCalledWith(expect.objectContaining({capture:expect.objectContaining({hash:null,positionKnown:false})}));off();
 const legacy=vi.fn(),retire=onOpenLocation(legacy);openCapturedLocation("helpers.py",99,"a".repeat(64),current,1);expect(legacy).not.toHaveBeenCalled();retire();
});
</storycode:file>

<a id="output-60a64147ca82"></a>
## `apps/web/src/shell/TreeFindReplace.test.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Find And Replace Is Exhaustive, And Refuses What It Would Undo](contract.md).

<a id="f-60a64147ca82-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-60a64147ca82-expression_statement">
// Guarantee: docs/guarantees/search/find-and-replace-is-exhaustive.md
import { act, cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import { afterEach, expect, it, vi } from "vitest";
import { api } from "../api/client";
import { UiActions } from "../lib/uiActions";
import { UiActionContext } from "../lib/uiActionBridge";
import { TreeFindReplace } from "./TreeFindReplace";
Object.defineProperty(HTMLDialogElement.prototype, "showModal", { configurable: true, value: function (this: HTMLDialogElement) { this.open = true; } });
Object.defineProperty(HTMLDialogElement.prototype, "close", { configurable: true, value: function (this: HTMLDialogElement) { this.open = false; this.dispatchEvent(new Event("close")); } });
afterEach(() => { cleanup(); vi.restoreAllMocks(); });
</storycode:copy>
<a id="f-60a64147ca82-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-60a64147ca82-expression_statement-2">
it("discloses search, validates hit identity and replaces with observed hashes", async () => {
  const find = vi.spyOn(api, "find").mockResolvedValue({ files: [{ path: "source.md", source_hash: "a".repeat(64), matches: [{ line: 3, text: "old", at: [{ column: 0, length: 3 }] }] }], truncated: false });
  const replace = vi.spyOn(api, "replaceAll").mockResolvedValue({ changed: [], skipped: [{ path: "source.md", matches: 1, reason: "source_changed" }], replacements: 0 });
  const open = vi.fn(), replaced = vi.fn();
  const registry = new UiActions({ workspace: "practice", window: "one" }, () => true, async () => {});
  render(<UiActionContext.Provider value={registry}><TreeFindReplace onOpenHit={open} onReplaced={replaced} /></UiActionContext.Provider>);
  expect(registry.groups().groups).toEqual(["folder-find-disclosures"]);
  let n = 0;
  const invoke = async (parent: string, label: string, arguments_ = {}) => {
    const action = registry.observe(parent).actions.find(action => action.label === label)!;
    let result; await act(async () => { result = await registry.act(registry.scope, { id: "python:turn", kind: "agent" }, { handle: action.handle, arguments: arguments_, request_id: String(++n) }); }); return result;
  };
  await invoke("folder-find-disclosures", "Set folder find visibility", { open: true });
  const parent = registry.groups().groups.find(group => group.startsWith("folder-find:"))!;
  await invoke(parent, "Set folder search query and options", { query: "old", case: false, whole_word: false, regex: false });
  await waitFor(() => expect(registry.observe(parent).actions.find(action => action.label === "Open observed folder search hit")?.enabled).toBe(true));
  expect(find).toHaveBeenCalledWith("old", { case: false, whole_word: false, regex: false });
  expect(await invoke(parent, "Open observed folder search hit", { path: "source.md", line: 4 })).toMatchObject({ outcome: { status: "unavailable" } });
  await invoke(parent, "Set folder replacement draft", { text: "new" });
  expect(await invoke(parent, "Replace folder matches")).toMatchObject({ outcome: { value: { changed_files: 0, skipped_files: 1, replacements: 0 } } });
  expect(replace).toHaveBeenCalledWith("old", "new", { case: false, whole_word: false, regex: false }, ["source.md"], { "source.md": "a".repeat(64) });
  expect(replaced).toHaveBeenCalledWith(expect.objectContaining({ skipped: [expect.objectContaining({ reason: "source_changed" })] }));
  await waitFor(() => expect(registry.observe(parent).actions.find(action => action.label === "Open observed folder search hit")?.enabled).toBe(true));
  await invoke(parent, "Open observed folder search hit", { path: "source.md", line: 3 });
  expect(open).toHaveBeenCalledWith(expect.objectContaining({path: "source.md", source_hash: "a".repeat(64)}),
    {line: 3, text: "old", at: [{column: 0, length: 3}]});
  expect(screen.queryByRole("dialog", {name: "Search files"})).toBeNull();
});
// Contract: .hickory-source/guarantees/search/find-and-replace-is-exhaustive/contract.md
it("opens one modal search with replacement and all match options", () => {
  const rendered = render(<TreeFindReplace onOpenHit={vi.fn()} onReplaced={vi.fn()} />);
  expect(screen.queryByPlaceholderText("Find")).toBeNull();
  fireEvent.click(screen.getByRole("button", { name: "Search files" }));
  expect(screen.getByRole("dialog", { name: "Search files" })).toBeTruthy();
  expect(rendered.container.querySelector("dialog")).toBeNull();
  expect(screen.getByPlaceholderText("Replace with")).toBeTruthy();
  for (const name of ["Match case", "Whole word", "Regular expression"]) expect(screen.getByRole("button", { name })).toBeTruthy();
  fireEvent.click(screen.getByRole("button", { name: "Close find" }));
  expect(screen.queryByRole("dialog")).toBeNull();
});

it("reports a publication refusal in the existing search dialog", async () => {
  vi.spyOn(api, "find").mockResolvedValue({
    files: [{ path: "source.txt", source_hash: "a".repeat(64), matches: [{ line: 1, text: "old", at: [{ column: 0, length: 3 }] }] }],
    truncated: false,
  });
  const notice = "Another workspace entry publication is active. Preserve source and retry.";
  vi.spyOn(api, "replaceAll").mockResolvedValue({
    changed: [], replacements: 0,
    skipped: [{ path: "source.txt", matches: 1, reason: "source_publication_refused", notice }],
  });
  render(<TreeFindReplace onOpenHit={vi.fn()} onReplaced={vi.fn()} />);
  fireEvent.click(screen.getByRole("button", { name: "Search files" }));
  fireEvent.change(screen.getByPlaceholderText("Find"), { target: { value: "old" } });
  fireEvent.change(screen.getByPlaceholderText("Replace with"), { target: { value: "new" } });
  fireEvent.click(await screen.findByRole("button", { name: "Replace in 1 file" }));
  await waitFor(() => expect(screen.getByRole("status").textContent).toContain(`Skipped 1 file. ${notice}`));
});
</storycode:copy>

### Assemble `apps/web/src/shell/TreeFindReplace.test.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/shell/TreeFindReplace.test.tsx"><storycode:paste select="#f-60a64147ca82-expression_statement"/><storycode:paste select="#f-60a64147ca82-expression_statement-2"/></storycode:file>

<a id="output-a222850e0cd6"></a>
## `apps/web/src/shell/TreeFindReplace.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Find And Replace Is Exhaustive, And Refuses What It Would Undo](contract.md).

<a id="f-a222850e0cd6-TreeFindReplace"></a>
### `TreeFindReplace`

The magnifying glass opens a native modal containing the existing query, replacement, options and per-file results. Escape and Close restore the file-list control without reflow. Source-identity and generated-file guards still belong to the existing replacement request, independent of presentation.

Find and replace across the whole folder, at the top of the tree.
It lives here rather than in an overlay because it is not a question you
ask and dismiss — it is a list you work through, ticking files, while the
tree beneath it stays where it was. The ranked search overlay (⌘⇧F) is the
other thing, and stays: "where is the bit about invoices" and "rename this
symbol in 40 files" are different jobs with different right answers.
Two rules the UI exists to enforce:
- **A generated file is shown and refused.** Not hidden: its matches are
real and worth reading. But replace will not write it, because the next
weave would undo the edit — so the row says which document to change
instead, which is also the change that fixes every other copy.
- **Nothing is written until Replace is pressed.** The preview and the
write use the same matcher on the server (one pattern, built once), so
the list cannot describe a different edit from the one performed.

<storycode:copy id="f-a222850e0cd6-TreeFindReplace">
// Folder find and replace lives in a modal: opening options and results
// must not push the file list away from the row the reader was using.
import { useCallback, useEffect, useId, useRef, useState } from "react";
import { createPortal } from "react-dom";
import { useUiCommands, useUiRevision } from "../lib/uiActionBridge";
import type { UiCommand, UiField } from "../lib/uiActions";

import { api } from "../api/client";
import type { FindFile, FindMatch, FindOptions, ReplaceResponse } from "../api/types";

export function TreeFindReplace({
  onOpenHit,
  onReplaced,
}: {
  /** The workspace verifies the saved file and its observed coordinates. */
  onOpenHit: (file: FindFile, match: FindMatch) => void;
  /** A write happened — the tree and any open buffer should refresh. */
  onReplaced: (result: ReplaceResponse) => void;
}) {
  const instance = useId(); const parent = `folder-find:${instance}`;
  const [open, setOpen] = useState(false);
  const [query, setQuery] = useState("");
  const [replacement, setReplacement] = useState("");
  const [options, setOptions] = useState<FindOptions>({});
  const [result, setResult] = useState<{ files: FindFile[]; truncated: boolean } | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [busy, setBusy] = useState(false);
  const [report, setReport] = useState<ReplaceResponse | null>(null);
  const [reload, setReload] = useState(0);
  const inputRef = useRef<HTMLInputElement>(null);
  const dialogRef = useRef<HTMLDialogElement>(null);
  const searchButton = useRef<HTMLButtonElement>(null);

  useEffect(() => {
    if (open) { if (!dialogRef.current?.open) dialogRef.current?.showModal(); inputRef.current?.focus(); }
    else if (dialogRef.current?.open) dialogRef.current.close();
  }, [open]);

  // A keystroke is not a question — a pause is. Guarded against a slow
  // earlier answer landing after a faster later one.
  useEffect(() => {
    if (!open) return;
    const q = query;
    if (!q) {
      setResult(null);
      setError(null);
      return;
    }
    let live = true;
    setResult(null);
    const timer = window.setTimeout(() => {
      api.find(q, options).then(
        (found) => {
          if (!live) return;
          setResult(found);
          setError(null);
        },
        (e: unknown) => {
          if (!live) return;
          setResult(null);
          setError(e instanceof Error ? e.message : String(e));
        },
      );
    }, 250);
    return () => {
      live = false;
      window.clearTimeout(timer);
    };
  }, [open, query, options, reload]);

  const writable = (result?.files ?? []).filter((f) => !f.generated_by);
  const total = (result?.files ?? []).reduce(
    (n, f) => n + f.matches.reduce((m, line) => m + line.at.length, 0),
    0,
  );

  const sourceGuardAvailable = writable.length > 0 && writable.every(file => typeof file.source_hash === "string" && /^(sha256:)?[a-f0-9]{64}$/.test(file.source_hash));
  const runReplace = useCallback(async (requireSource = false) => {
    if (!query || writable.length === 0 || busy) return { error: "Find writable matches and wait for the current operation" };
    if (result?.truncated) return { error: "Narrow the query until the search response is complete before replacing" };
    if (requireSource && !sourceGuardAvailable) return { error: "The current host did not supply source identities. Refresh search with an updated host before replacing" };
    setBusy(true); setReport(null);
    try {
      const done = await api.replaceAll(query, replacement, options, writable.map(file => file.path), sourceGuardAvailable ? Object.fromEntries(writable.map(file => [file.path, file.source_hash!])) : undefined);
      setReport(done); onReplaced(done); setResult(null); setReload(value => value + 1);
      return { result: done };
    } catch (e) { const error = e instanceof Error ? e.message : String(e); setError(error); return { error }; }
    finally { setBusy(false); }
  }, [query, replacement, options, writable, onReplaced, busy, sourceGuardAvailable, result?.truncated]);
  const revision = useUiRevision(() => [open, query, replacement, options, result, error, busy, report]);
  const commands: { key: string; command: UiCommand }[] = [];
  const openMatch = (file: FindFile, match: FindMatch) => {
    // Release the modal before the destination read completes.
    setOpen(false);
    onOpenHit(file, match);
  };
  function add(id: string, label: string, parameters: Record<string, UiField>, execute: UiCommand["execute"], enabled = true, group = parent, reason?: string) {
    commands.push({ key: `${parent}/${id}`, command: { label, parent: group, subject: parent, parameters, prerequisites: ["Search matches are retained observations, not complete edit baselines"], read: () => ({ revision: revision(), enabled, reason }), execute } });
  }
  add("open", "Set folder find visibility", { open: { type: "boolean" } }, async args => { setOpen(Boolean(args.open)); return { status: "completed", value: { open: Boolean(args.open) } }; }, true, "folder-find-disclosures");
  if (open) {
    add("query", "Set folder search query and options", { query: { type: "string", maxLength: 8192 }, case: { type: "boolean" }, whole_word: { type: "boolean" }, regex: { type: "boolean" } }, async args => { setQuery(String(args.query)); setOptions({ case: Boolean(args.case), whole_word: Boolean(args.whole_word), regex: Boolean(args.regex) }); return { status: "completed", value: { dispatch: "search requested", result: "Read the actual asynchronous search response or error" } }; }, !busy);
    add("replacement", "Set folder replacement draft", { text: { type: "string", maxLength: 32768 } }, async args => { setReplacement(String(args.text)); return { status: "completed", value: { applied: false } }; }, !busy);
    add("read", "Read folder search state bytes", { offset: { type: "number", minimum: 0, maximum: 100000000, integer: true }, limit: { type: "number", minimum: 1, maximum: 8192, integer: true } }, async args => {
      const bytes = new TextEncoder().encode(JSON.stringify({ query, replacement, options, result, error, busy, report, edit_baseline: false, interpretation: "A null result has no current search response; inspect errors and truncation" }));
      const offset = Number(args.offset), end = Math.min(bytes.length, offset + Number(args.limit));
      if (offset > bytes.length) return { status: "unavailable", reason: "Offset exceeds current search state" };
      return { status: "completed", value: { encoding: "JSON encoded as UTF-8 bytes", bytes: [...bytes.slice(offset, end)], span: [offset, end], total_bytes: bytes.length, next: end < bytes.length ? end : null } };
    });
    add("hit", "Open observed folder search hit", { path: { type: "string", maxLength: 8192 }, line: { type: "number", minimum: 1, maximum: 100000000, integer: true } }, async args => {
      const file = result?.files.find(file => file.path === args.path);
      const match = file?.matches.find(match => match.line === args.line);
      if (!file || !match) return { status: "unavailable", reason: "Hit does not belong to this observed search response" };
      openMatch(file, match); return { status: "completed", value: { dispatch: "navigation requested", path: file.path, line: args.line } };
    }, !!result);
    add("replace", "Replace folder matches", {}, async () => {
      const outcome = await runReplace(true);
      return outcome.result ? { status: "completed", value: { replacements: outcome.result.replacements, changed_files: outcome.result.changed.length, skipped_files: outcome.result.skipped.length, result: "Read the actual per-file report; skipped source changes and generated files remain unmodified" } } : { status: "unavailable", reason: outcome.error ?? "Replacement unavailable" };
    }, !busy && !!query && sourceGuardAvailable && !result?.truncated, parent, "Find complete fresh writable matches with source identities; narrow truncated results");
  }
  useUiCommands(commands);
  const skipNotice = report?.skipped.find(file => file.notice)?.notice;

  return <>
    <div style={{ display: "flex", justifyContent: "flex-end", height: 28 }}><button ref={searchButton} type="button" aria-label="Search files" title="Search files" onClick={() => setOpen(true)} style={{ background: "transparent", border: 0, color: "var(--fg)", cursor: "pointer" }}>
      <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" aria-hidden="true"><circle cx="10" cy="10" r="6"/><path d="m15 15 6 6"/></svg>
    </button></div>
    {open && createPortal(<dialog ref={dialogRef} className="tree-find" aria-label="Search files" onCancel={() => setOpen(false)} onClose={() => { setOpen(false); searchButton.current?.focus(); }} style={{ width: "min(680px, 85vw)", maxHeight: "80vh", overflow: "auto", background: "var(--bg-raised)", color: "var(--fg)", border: "1px solid var(--border)", borderRadius: 8 }}>
      <div className="tree-find__fields">
        <input
          ref={inputRef}
          className="tree-find__input"
          type="search"
          placeholder="Find"
          value={query}
          onChange={(e) => setQuery(e.target.value)}
          onKeyDown={(e) => {
            if (e.key === "Escape") setOpen(false);
          }}
        />
        <input
          className="tree-find__input"
          type="text"
          placeholder="Replace with"
          value={replacement}
          onChange={(e) => setReplacement(e.target.value)}
        />
        <button
          type="button"
          className="tree-find__close"
          aria-label="Close find"
          data-tip="Close"
          onClick={() => setOpen(false)}
        >
          ×
        </button>
      </div>

      <div className="tree-find__options" role="group" aria-label="Match options">
        {(
          [
            ["case", "Aa", "Match case"],
            ["whole_word", "ab|", "Whole word"],
            ["regex", ".*", "Regular expression"],
          ] as const
        ).map(([key, glyph, label]) => (
          <button
            key={key}
            type="button"
            className={`tree-find__toggle${options[key] ? " tree-find__toggle--on" : ""}`}
            aria-pressed={options[key] === true}
            aria-label={label}
            data-tip={label}
            onClick={() => setOptions((current) => ({ ...current, [key]: !current[key] }))}
          >
            {glyph}
          </button>
        ))}
      </div>

      {error && (
        <p className="error tree-find__error" role="alert">
          {error}
        </p>
      )}

      {result && (
        <p className="tree-find__summary" role="status">
          {total === 0
            ? "No matches."
            : `${total} match${total === 1 ? "" : "es"} in ${result.files.length} file${
                result.files.length === 1 ? "" : "s"
              }${result.truncated ? " — and more; narrow the pattern." : ""}`}
        </p>
      )}

      {result && total > 0 && (
        <div className="tree-find__actions">
          <button
            type="button"
            className="btn btn-small btn-primary"
            disabled={busy || writable.length === 0 || result?.truncated}
            onClick={() => void runReplace()}
            data-tip={busy ? "An operation is already in progress." : writable.length === 0 ? "There are no writable matches in this search." : result?.truncated ? "Narrow the search so every match can be reviewed before replacing." :
              writable.length === 0
                ? "Every match is in a generated file — change the document instead"
                : "Rewrite every match in the files that can be written"
            }
          >
            {busy ? "Replacing…" : `Replace in ${writable.length} file${writable.length === 1 ? "" : "s"}`}
          </button>
        </div>
      )}

      {report && (
        <p className="tree-find__summary" role="status">
          Replaced {report.replacements} in {report.changed.length} file
          {report.changed.length === 1 ? "" : "s"}.
          {report.skipped.length > 0 &&
            ` Skipped ${report.skipped.length} file${report.skipped.length === 1 ? "" : "s"}.`}
          {skipNotice && ` ${skipNotice}`}
        </p>
      )}

      <ul className="tree-find__files">
        {(result?.files ?? []).map((file) => (
          <li key={file.path} className={file.generated_by ? "tree-find__file--generated" : undefined}>
            <p className="tree-find__path mono">
              {file.path}
              {file.generated_by && (
                <span
                  className="tree-find__generated"
                  data-tip="Written by a document — replace would be undone by the next weave. Change the document instead."
                >
                  generated
                </span>
              )}
            </p>
            <ul>
              {file.matches.map((match) => (
                <li key={match.line}>
                  <button
                    type="button"
                    className="tree-find__hit mono"
                    onClick={() => openMatch(file, match)}
                  >
                    <span className="tree-find__line">{match.line}</span>
                    <span className="tree-find__text">{match.text.trim()}</span>
                  </button>
                </li>
              ))}
            </ul>
          </li>
        ))}
      </ul>
    </dialog>, document.body)}
  </>;
}
</storycode:copy>

### Assemble `apps/web/src/shell/TreeFindReplace.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/shell/TreeFindReplace.tsx"><storycode:paste select="#f-a222850e0cd6-TreeFindReplace"/></storycode:file>

<a id="output-51c37beeedd8"></a>
## `crates/hickory-cli/src/serve/find.rs`

Related contracts: [Local History Is The Interval Below The Commit](../../authoring/local-history-is-the-interval-below-the-commit/contract.md), [Find And Replace Is Exhaustive, And Refuses What It Would Undo](contract.md).

<a id="f-51c37beeedd8-MAX_FILE_BYTES"></a>
### `MAX_FILE_BYTES`

Exhaustive find, and replace, across the folder.
Deliberately NOT `/api/search`. That one is ranked — BM25 plus embeddings,
top-k — which is the right shape for "where is the thing about invoices"
and the wrong shape entirely for replace: a ranked answer is a *sample*,
and replacing across a sample silently changes some of the occurrences.
This one is exhaustive, ordered by path, and reports when it stopped.
## What replace refuses
A **generated** file. Its bytes come from a document, and writing to it
either loses the edit at the next weave or fights the up-loop for it. The
honest answer is to say so and name the document, so the reader can make
the change where it will survive — which is also the change that fixes
every other copy of it. See `declared_outputs` in `api.rs`.
A **`.md` document** is fair game: it is source, and a rename inside one
is exactly the edit somebody means.

<storycode:copy id="f-51c37beeedd8-MAX_FILE_BYTES">
//! Exhaustive find, and replace, across the folder.
//!
//! Deliberately NOT `/api/search`. That one is ranked — BM25 plus embeddings,
//! top-k — which is the right shape for "where is the thing about invoices"
//! and the wrong shape entirely for replace: a ranked answer is a *sample*,
//! and replacing across a sample silently changes some of the occurrences.
//! This one is exhaustive, ordered by path, and reports when it stopped.
//!
//! ## What replace refuses
//!
//! A **generated** file. Its bytes come from a document, and writing to it
//! either loses the edit at the next weave or fights the up-loop for it. The
//! honest answer is to say so and name the document, so the reader can make
//! the change where it will survive — which is also the change that fixes
//! every other copy of it. See `declared_outputs` in `api.rs`.
//!
//! A **`.md` document** is fair game: it is source, and a rename inside one
//! is exactly the edit somebody means.

use std::collections::HashMap;
use std::path::{Path, PathBuf};

use axum::Json;
use axum::extract::{Query, State};
use serde::Deserialize;
use serde_json::{Value, json};

use super::LocalState;
use super::api::{ApiError, ApiResult};

/// Files bigger than this are skipped. A find that has to read a 200MB build
/// artefact to tell you it is not there has already wasted more of your time
/// than the answer is worth.
const MAX_FILE_BYTES: u64 = 4 * 1024 * 1024;

</storycode:copy>
<a id="f-51c37beeedd8-MAX_MATCHES"></a>
### `MAX_MATCHES`

Stop after this many matches. A pattern like `e` matches a million times
in a real repository, and a listing nobody can read is not an answer.

<storycode:copy id="f-51c37beeedd8-MAX_MATCHES">
/// Stop after this many matches. A pattern like `e` matches a million times
/// in a real repository, and a listing nobody can read is not an answer.
const MAX_MATCHES: usize = 5_000;

</storycode:copy>
<a id="f-51c37beeedd8-FindParams"></a>
### `FindParams`

<storycode:copy id="f-51c37beeedd8-FindParams">
#[derive(Deserialize)]
pub struct FindParams {
    /// The pattern. Literal unless `regex` is set.
    pub q: String,
    #[serde(default)]
    pub regex: bool,
    /// Case-sensitive when set; insensitive is the default, because that is
    /// what someone typing a word into a box means.
    #[serde(default)]
    pub case: bool,
    #[serde(default)]
    pub whole_word: bool,
}

</storycode:copy>
<a id="f-51c37beeedd8-matcher"></a>
### `matcher`

Build the matcher these parameters describe.
Every flag is a change to the PATTERN rather than a branch in the loop, so
find and replace cannot end up matching differently — which would be the
worst possible bug in a tool like this: a preview that does not describe
the write.

<storycode:copy id="f-51c37beeedd8-matcher">
/// Build the matcher these parameters describe.
///
/// Every flag is a change to the PATTERN rather than a branch in the loop, so
/// find and replace cannot end up matching differently — which would be the
/// worst possible bug in a tool like this: a preview that does not describe
/// the write.
fn matcher(params: &FindParams) -> Result<regex::Regex, ApiError> {
    if params.q.is_empty() {
        return Err(ApiError::bad_request("the pattern q= must not be empty"));
    }
    let body = if params.regex {
        params.q.clone()
    } else {
        regex::escape(&params.q)
    };
    let bounded = if params.whole_word {
        format!(r"\b(?:{body})\b")
    } else {
        body
    };
    let cased = if params.case {
        bounded
    } else {
        format!("(?i){bounded}")
    };
    regex::Regex::new(&cased).map_err(|e| {
        ApiError::bad_request(format!(
            "that is not a valid regular expression: {e}\n  \
             Turn the regex option off to search for it literally."
        ))
    })
}

</storycode:copy>
<a id="f-51c37beeedd8-line_hits"></a>
### `line_hits`

One matched line, with enough to render a row and to jump to it.

<storycode:copy id="f-51c37beeedd8-line_hits">
/// One matched line, with enough to render a row and to jump to it.
fn line_hits(regex: &regex::Regex, text: &str, budget: &mut usize) -> Vec<Value> {
    let mut out = Vec::new();
    for (index, line) in text.lines().enumerate() {
        if *budget == 0 {
            break;
        }
        let mut columns = Vec::new();
        for m in regex.find_iter(line) {
            // A zero-width match (`^`, `\b`) would otherwise report every
            // position on the line and replace nothing.
            if m.is_empty() {
                continue;
            }
            columns.push(json!({ "column": m.start(), "length": m.len() }));
            *budget -= 1;
            if *budget == 0 {
                break;
            }
        }
        if !columns.is_empty() {
            out.push(json!({
                "line": index + 1,
                // The whole line, so a result row shows the match in context
                // without a second request per hit.
                "text": line,
                "at": columns,
            }));
        }
    }
    out
}

</storycode:copy>
<a id="f-51c37beeedd8-walk_text_files"></a>
### `walk_text_files`

Every text file under the root, in path order, with its contents.

<storycode:copy id="f-51c37beeedd8-walk_text_files">
/// Every text file under the root, in path order, with its contents.
fn walk_text_files(root: &Path) -> Vec<(String, PathBuf, String)> {
    let mut files = Vec::new();
    let walker = ignore::WalkBuilder::new(root)
        .hidden(true)
        .git_ignore(true)
        .require_git(false)
        .git_global(false)
        .filter_entry(|e| e.file_name() != ".hick-cache" && e.file_name() != "node_modules")
        .build();
    for entry in walker.flatten() {
        if !entry.file_type().is_some_and(|t| t.is_file()) {
            continue;
        }
        if entry.metadata().map(|m| m.len()).unwrap_or(u64::MAX) > MAX_FILE_BYTES {
            continue;
        }
        let Ok(rel) = entry.path().strip_prefix(root) else {
            continue;
        };
        // Not UTF-8 is not an error: it is a binary file, and a find over the
        // folder should not stop at the first PNG.
        let Ok(text) = std::fs::read_to_string(entry.path()) else {
            continue;
        };
        files.push((
            rel.to_string_lossy().replace('\\', "/"),
            entry.path().to_path_buf(),
            text,
        ));
    }
    files.sort_by(|a, b| a.0.cmp(&b.0));
    files
}

</storycode:copy>
<a id="f-51c37beeedd8-find"></a>
### `find`

`GET /api/find?q=…` — every match in the folder, in path order.

<storycode:copy id="f-51c37beeedd8-find">
/// `GET /api/find?q=…` — every match in the folder, in path order.
pub async fn find(
    State(state): State<LocalState>,
    Query(params): Query<FindParams>,
) -> ApiResult<Json<Value>> {
    let regex = matcher(&params)?;
    let root = state.index.root().to_path_buf();
    let generated = generated_map(&state);

    let (files, truncated) = tokio::task::spawn_blocking(move || {
        let mut budget = MAX_MATCHES;
        let mut out = Vec::new();
        for (rel, _, text) in walk_text_files(&root) {
            if budget == 0 {
                return (out, true);
            }
            let hits = line_hits(&regex, &text, &mut budget);
            if hits.is_empty() {
                continue;
            }
            out.push(json!({
                "path": rel,
                "source_hash": hick_context_protocol::digest(text.as_bytes()),
                "matches": hits,
                // Named here so the UI can grey out what replace will refuse
                // BEFORE anyone presses the button.
                "generated_by": super::api::generated_by(&generated, &rel),
            }));
        }
        (out, budget == 0)
    })
    .await
    .map_err(|e| ApiError::internal(format!("the find task failed: {e}")))?;

    Ok(Json(json!({ "files": files, "truncated": truncated })))
}

</storycode:copy>
<a id="f-51c37beeedd8-ReplaceBody"></a>
### `ReplaceBody`

<storycode:copy id="f-51c37beeedd8-ReplaceBody">
#[derive(Deserialize)]
pub struct ReplaceBody {
    #[serde(flatten)]
    pub find: FindParams,
    /// What each match becomes. `$1` and friends work when `regex` is set.
    pub replacement: String,
    /// Only these paths, when given — how "replace in the files I ticked"
    /// is expressed. Absent means every file that matches.
    #[serde(default)]
    pub paths: Option<Vec<String>>,
    /// Guard the exact files returned by a previous find response.
    #[serde(default)]
    pub expected_sources: Option<HashMap<String, String>>,
}

</storycode:copy>
<a id="f-51c37beeedd8-replace"></a>
### `replace`

`POST /api/find/replace` — rewrite every match, and say what was skipped.

Replacement acquires one root-wide lease for the complete intended content batch, then rechecks current generated ownership and physical source guards before recording one grouped history act for exactly the admitted writes. A contended batch returns typed skips with no history act or source effects. Recheck the observed source hash after admission even for legacy requests without an explicit expected hash: the scanned text is the preimage of the replacement. Generated directory-prefix claims use the same lookup as the preview; an exact-map lookup alone would miss a volume's descendants. The engine captures the physical guard with its initial matched text and retains it through admission; a same-byte replacement during that interval refuses. Legacy clients still supply a SHA-only observation, so physical replacement before the request reaches engine planning is not distinguished by that wire protocol.

<storycode:copy id="f-51c37beeedd8-replace">
/// `POST /api/find/replace` — rewrite every match, and say what was skipped.
pub async fn replace(
    State(state): State<LocalState>,
    Json(body): Json<ReplaceBody>,
) -> ApiResult<Json<Value>> {
    if let Some(expected) = &body.expected_sources {
        let paths: std::collections::HashSet<_> = body
            .paths
            .as_ref()
            .ok_or_else(|| {
                ApiError::bad_request("Source-guarded replacement requires explicit paths")
            })?
            .iter()
            .collect();
        if paths.len() != expected.len()
            || expected.iter().any(|(path, hash)| {
                !paths.contains(path)
                    || hash.trim_start_matches("sha256:").len() != 64
                    || !hash
                        .trim_start_matches("sha256:")
                        .bytes()
                        .all(|b| b.is_ascii_hexdigit())
            })
        {
            return Err(ApiError::bad_request(
                "Each selected path needs its observed source SHA-256",
            ));
        }
    }
    let regex = matcher(&body.find)?;
    let root = state.index.root().to_path_buf();
    let generated = generated_map(&state);
    let only: Option<std::collections::HashSet<String>> =
        body.paths.map(|list| list.into_iter().collect());
    let replacement = body.replacement.clone();
    let expected = body.expected_sources;

    let find = body.find.q.clone();
    let result = tokio::task::spawn_blocking(move || -> Result<Value, String> {
        let mut changed = Vec::new();
        let mut skipped = Vec::new();
        let mut total = 0usize;
        // Collected first, written second. A replace is the batch writer this
        // whole design is shaped around: forty files in one act, so undoing
        // it is one act too rather than forty reverts done in the right order
        // by hand. Recording per file as we went would produce forty acts and
        // make the undo useless.
        let mut writes: Vec<(std::path::PathBuf, Vec<u8>)> = Vec::new();
        let mut planned = Vec::new();
        let mut original_guards=std::collections::BTreeMap::new();
        let mut seen = std::collections::HashSet::new();
        for (rel, absolute, text) in walk_text_files(&root) {
            if only.as_ref().is_some_and(|set| !set.contains(&rel)) {
                continue;
            }
            seen.insert(rel.clone());
            let source_hash = hick_context_protocol::digest(text.as_bytes());
            if expected.as_ref().is_some_and(|expected| !expected.get(&rel).is_some_and(|hash| hash.trim_start_matches("sha256:").eq_ignore_ascii_case(source_hash.trim_start_matches("sha256:")))) {
                skipped.push(json!({"path":rel,"matches":0,"reason":"source_changed","observed_source_hash":source_hash}));
                continue;
            }
            let count = regex.find_iter(&text).filter(|m| !m.is_empty()).count();
            if count == 0 {
                continue;
            }
            // The refusal, and the reason. Writing here either loses the edit
            // at the next weave or fights the up-loop for it.
            if let Some(doc) = super::api::generated_by(&generated, &rel) {
                skipped.push(json!({
                    "path": rel,
                    "matches": count,
                    "reason": "generated",
                    "document": doc,
                }));
                continue;
            }
            let next = regex.replace_all(&text, replacement.as_str()).into_owned();
            if next == text {
                continue;
            }
            let observed=match super::source_history::read_observed(&root,&absolute,&rel){Ok(observed)=>observed,Err(reason)=>{skipped.push(json!({"path":rel,"matches":count,"reason":"source_changed","notice":reason}));continue;}};
            if observed.source!=text{skipped.push(json!({"path":rel,"matches":count,"reason":"source_changed"}));continue;}
            let Some(guard)=observed.save_guard else{skipped.push(json!({"path":rel,"matches":count,"reason":"source_identity_unavailable","notice":observed.save_guard_reason}));continue;};
            original_guards.insert(rel.clone(),guard);
            writes.push((absolute.clone(), next.into_bytes()));
            planned.push((rel, absolute, source_hash, count));
        }
        if let Some(expected) = &expected {
            for path in expected.keys().filter(|path| !seen.contains(*path)) {
                skipped.push(json!({"path":path,"matches":0,"reason":"source_unavailable"}));
            }
        }

        if writes.is_empty(){return Ok(json!({"changed":changed,"skipped":skipped,"replacements":0}))}
        state.resource_root.check(&root)?;
        let paths:Vec<_>=writes.iter().map(|(path,_)|path.clone()).collect();
        let publication=match super::workspace_entry_authority::acquire_source_batch_coordination(&root,&paths){Ok(lease)=>lease,Err(reason)=>{
            for(relative,_,_,count)in &planned{skipped.push(json!({"path":relative,"matches":count,"reason":"source_publication_refused","notice":reason}));}
            return Ok(json!({"changed":changed,"skipped":skipped,"replacements":0}));
        }};
        if let Err(reason)=publication.check(){for(relative,_,_,count)in &planned{skipped.push(json!({"path":relative,"matches":count,"reason":"source_publication_refused","notice":reason}));}return Ok(json!({"changed":changed,"skipped":skipped,"replacements":0}));}
        // Filter under the one held lease, before the grouped inverse exists.
        // Equal bytes from a replaced inode do not satisfy the captured guard.
        let claims=generated_map(&state);let mut admitted=Vec::new();let mut guards=Vec::new();
        let candidates=std::mem::take(&mut writes);
        for((absolute,bytes),(relative,_,source_hash,count))in candidates.into_iter().zip(planned){
            if let Some(doc)=super::api::generated_by(&claims,&relative){skipped.push(json!({"path":relative,"matches":count,"reason":"generated","document":doc}));continue;}
            let observed=match super::source_history::read_observed(&root,&absolute,&relative){Ok(observed)=>observed,Err(reason)=>{skipped.push(json!({"path":relative,"matches":count,"reason":"source_changed_before_write","notice":reason}));continue;}};
            if hick_context_protocol::digest(observed.source.as_bytes())!=source_hash{skipped.push(json!({"path":relative,"matches":count,"reason":"source_changed_before_write"}));continue;}
            let guard=original_guards.remove(&relative).ok_or("Replacement lost its original physical source capture")?;
            if observed.save_guard.as_ref()!=Some(&guard){skipped.push(json!({"path":relative,"matches":count,"reason":"source_changed_before_write"}));continue;}
            if let Err(reason)=super::source_history::validate_observed_guard(&root,&absolute,&relative,&guard){skipped.push(json!({"path":relative,"matches":count,"reason":"source_changed_before_write","notice":reason}));continue;}
            writes.push((absolute,bytes));admitted.push((relative,source_hash,count));guards.push(guard);
        }
        if writes.is_empty(){return Ok(json!({"changed":changed,"skipped":skipped,"replacements":0}))}
        if let Err(reason)=publication.check(){for(relative,_,count)in &admitted{skipped.push(json!({"path":relative,"matches":count,"reason":"source_publication_refused","notice":reason}));}return Ok(json!({"changed":changed,"skipped":skipped,"replacements":0}));}
        // One inverse for exactly the admitted writes, recorded before effects.
        crate::history::record(&root,hickory_workspace::history::ActKind::Replace,Some(format!("{find} → {replacement}")),&writes);
        for(((absolute,bytes),(relative,source_hash,count)),guard)in writes.iter().zip(admitted).zip(guards){
            publication.check()?;
            if let Err(reason)=super::source_history::validate_observed_guard(&root,absolute,&relative,&guard){skipped.push(json!({"path":relative,"matches":count,"reason":"source_changed_before_write","notice":reason}));continue;}
            super::store::write_atomic(absolute,bytes).map_err(|error|format!("could not write {}: {error:#}",absolute.display()))?;
            publication.check()?;
            total+=count;changed.push(json!({"path":relative,"matches":count,"before_source_hash":source_hash,"after_source_hash":hick_context_protocol::digest(bytes)}));
        }
        Ok(json!({ "changed": changed, "skipped": skipped, "replacements": total }))
    })
    .await
    .map_err(|e| ApiError::internal(format!("the replace task failed: {e}")))?
    .map_err(ApiError::internal)?;

    Ok(Json(result))
}

</storycode:copy>
<a id="f-51c37beeedd8-generated_map"></a>
### `generated_map`

Output path → the id of the document that writes it.

<storycode:copy id="f-51c37beeedd8-generated_map">
/// Output path → the id of the document that writes it.
fn generated_map(state: &LocalState) -> super::api::GeneratedOutputs {
    super::api::generated_outputs(state.index.root(), &state.index)
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/find.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/find.rs"><storycode:paste select="#f-51c37beeedd8-MAX_FILE_BYTES"/><storycode:paste select="#f-51c37beeedd8-MAX_MATCHES"/><storycode:paste select="#f-51c37beeedd8-FindParams"/><storycode:paste select="#f-51c37beeedd8-matcher"/><storycode:paste select="#f-51c37beeedd8-line_hits"/><storycode:paste select="#f-51c37beeedd8-walk_text_files"/><storycode:paste select="#f-51c37beeedd8-find"/><storycode:paste select="#f-51c37beeedd8-ReplaceBody"/><storycode:paste select="#f-51c37beeedd8-replace"/><storycode:paste select="#f-51c37beeedd8-generated_map"/></storycode:file>

## Test the behavior: `source_guarded_replace_refuses_changed_bytes_and_accepts_a_fresh_observation`

This is the maintained test fragment from `crates/hickory-cli/tests/serve_find.rs`; its original guarantee annotation selects this narrative owner. Inspect the assertions below before treating the annotation as coverage.

<a id="f-18392dfca977-source_guarded_replace_refuses_changed_bytes_and_accepts_a_fresh_observation"></a>
### `source_guarded_replace_refuses_changed_bytes_and_accepts_a_fresh_observation`

<storycode:copy id="f-18392dfca977-source_guarded_replace_refuses_changed_bytes_and_accepts_a_fresh_observation">
// Guarantee: docs/guarantees/search/find-and-replace-is-exhaustive.md
#[tokio::test(flavor = "multi_thread")]
async fn source_guarded_replace_refuses_changed_bytes_and_accepts_a_fresh_observation() {
    let session = start(&[("source.txt", "old value\n")]).await;
    let (_, observed) = get(&session, "/api/find?q=old").await;
    let old_hash = observed["files"][0]["source_hash"].as_str().unwrap();
    std::fs::write(
        session.dir.path().join("source.txt"),
        "old changed independently\n",
    )
    .unwrap();
    let (status, refused) = post(&session, "/api/find/replace", json!({"q":"old","replacement":"new","paths":["source.txt"],"expected_sources":{"source.txt":old_hash}})).await;
    assert_eq!(status, 200, "{refused}");
    assert_eq!(refused["changed"], json!([]));
    assert_eq!(refused["skipped"][0]["reason"], "source_changed");
    assert_eq!(
        std::fs::read_to_string(session.dir.path().join("source.txt")).unwrap(),
        "old changed independently\n"
    );
    let (_, fresh) = get(&session, "/api/find?q=old").await;
    let (status, changed) = post(&session, "/api/find/replace", json!({"q":"old","replacement":"new","paths":["source.txt"],"expected_sources":{"source.txt":fresh["files"][0]["source_hash"]}})).await;
    assert_eq!(status, 200, "{changed}");
    assert_eq!(changed["replacements"], 1);
    assert_eq!(
        std::fs::read_to_string(session.dir.path().join("source.txt")).unwrap(),
        "new changed independently\n"
    );
    let (status, _) = post(
        &session,
        "/api/find/replace",
        json!({"q":"new","replacement":"other","paths":["source.txt"],"expected_sources":{}}),
    )
    .await;
    assert_eq!(status, 400);
}

</storycode:copy>

## Implementation review

### Implementation

- [apps/web/src/api/client.ts](../../../mechanisms/apps/web/src/api/client.ts.md#output-1e909407d4cd)
- [apps/web/src/lib/revealLine.ts](../../../mechanisms/apps/web/src/lib/revealLine.ts.md#output-bca672428db0)
- [apps/web/src/shell/TreeFindReplace.tsx](contract.md#output-a222850e0cd6)
- [crates/hickory-cli/src/serve/api.rs](../../../mechanisms/crates/hickory-cli/src/serve/api.rs.md#output-e71b04ae5298)
- [crates/hickory-cli/src/serve/find.rs](contract.md#output-51c37beeedd8)

### Tests and fixtures

- [apps/web/src/lib/revealLine.test.ts](contract.md#output-3bdafe22f219)
- [apps/web/src/shell/TreeFindReplace.test.tsx](contract.md#output-60a64147ca82)
- [crates/hickory-cli/tests/serve_find.rs](../../../mechanisms/crates/hickory-cli/tests/serve_find.rs.md#output-18392dfca977)

### Evidence status

- Implementation review: not verified. Retention does not renew an implementation review.
- Executed checks: [the run record](../../../evidence/focused-checks.md) lists actual executions.
- Human judgment: stakeholder priorities confirmed; individual requirement acceptance remains unrecorded.
- Dependencies: exact cited-file hashes are in the capture and source entries. Transitive source and environment changes can also stale evidence.

</storycode:doc>
