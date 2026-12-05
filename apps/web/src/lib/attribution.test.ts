import { afterEach, expect, it, vi } from "vitest";
import { EditorState } from "@codemirror/state";
import { EditorView } from "@codemirror/view";
import { act, renderHook, render, screen } from "@testing-library/react";
import { createElement } from "react";
import { AuthorshipLegend, authorColor, attributionProvider, installAttributionProvider, matchesRecordedPrompt, useAuthorshipPaint } from "./attribution";
import { blameGutter, authorshipField, setBlame, setAuthorshipShown } from "../editor/blameGutter";
afterEach(() => localStorage.clear());
// Guarantee: docs/guarantees/lineage/authorship-display-accepts-non-git-providers.md
it("accepts a non-Git provider and restores Git on removal", async () => {
  const remove = installAttributionProvider({ id: "receipts", label: "Editor receipts", lines: async () => [] });
  expect(attributionProvider().id).toBe("receipts");
  expect(await attributionProvider().lines("note.md")).toEqual([]);
  remove(); expect(attributionProvider().id).toBe("git");
});
it("clears attribution when the attributed text changes", () => {
  let state = EditorState.create({ doc: "agent words", extensions: blameGutter() });
  state = state.update({ effects: [setAuthorshipShown.of(true), setBlame.of([{ line: 1, commit: "abc", author: "Sam", email: "sam@example.com", time: 0, summary: "", uncommitted: false, origin: "agent" }])] }).state;
  expect(state.field(authorshipField).marks.size).toBe(1);
  state = state.update({ changes: { from: 0, to: 5, insert: "human" } }).state;
  expect(state.field(authorshipField).marks.size).toBe(0);
});
it("keeps credited-author colors stable", () => {
  expect(authorColor("sam@example.com")).toBe(authorColor("sam@example.com"));
  expect(authorColor("sam@example.com")).toBeGreaterThanOrEqual(0);
});

it("matches only the exact recorded prompt at its UTF-8 anchor", async () => {
  const cryptoModule = "node:crypto";
  const { webcrypto } = await import(cryptoModule);
  vi.stubGlobal("crypto", webcrypto);
  try {
    const prefix = "<hick:session>\n<hick:observation>🤖</hick:observation>\n";
    const element = '<hick:user turn="first" provider="local">Écrire</hick:user>';
    const source = prefix + element + "\n</hick:session>";
    const encode = (text: string) => new TextEncoder().encode(text);
    const hash = new Uint8Array(await crypto.subtle.digest("SHA-256", encode(element)));
    const anchor = {
      session: "sessions/example.md",
      sha256: "0".repeat(64),
      turn: "first",
      session_line: 3,
      start_byte: encode(prefix).length,
      end_byte: encode(prefix + element).length,
      element_sha256: Array.from(hash, byte => byte.toString(16).padStart(2, "0")).join(""),
    };
    expect(await matchesRecordedPrompt(source, anchor)).toBe(true);
    expect(await matchesRecordedPrompt(source + "\n", anchor)).toBe(true);
    expect(await matchesRecordedPrompt(source.replace("local", "other"), anchor)).toBe(false);
    expect(await matchesRecordedPrompt("\n" + source, anchor)).toBe(false);
  } finally {
    vi.unstubAllGlobals();
  }
});

it("shows overlapping recorded totals and fades only the agent span of a mixed line", () => {
  const source = "human 🤖agent";
  const reading = { source_hash: "fixture", total: 1, human: 1, agent: 1, agent_ranges: [[6, 13]] as [number, number][] };
  const editor = new EditorView({ state: EditorState.create({ doc: source }), parent: document.body });
  const paint = renderHook(() => useAuthorshipPaint(editor, reading, source));
  const legend = render(createElement(AuthorshipLegend, { source, reading }));
  try {
    expect(editor.contentDOM.querySelector(".cm-recorded-agent-text")?.textContent).toBe("🤖agent");
    expect(screen.getByText("1/1 lines human authored")).toBeTruthy();
    expect(screen.getByText("1/1 lines AI authored").style.opacity).toBe("0.76");
    act(() => editor.dispatch({ changes: { from: 0, insert: "draft " } }));
    expect(editor.contentDOM.querySelector(".cm-recorded-agent-text")).toBeNull();
  } finally {
    legend.unmount();
    paint.unmount();
    editor.destroy();
  }
});
