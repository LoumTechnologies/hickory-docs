// @vitest-environment jsdom
// Guarantees: agent/the-agent-pane-is-a-live-document.md; agent/an-answer-in-the-agent-pane-has-ribbons.md.
import { useState } from "react";
import { act, cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import { afterEach, describe, expect, it, vi } from "vitest";
import { EditorView } from "@codemirror/view";
import { undo } from "@codemirror/commands";
import { ConversationEditor, focusConversationResponse } from "./ConversationEditor";
import { responseStart } from "../editor/protectedPrefix";
import { installMockHandler } from "../api/client";
import { lensSources } from "../lib/lensSources";
import type { AgentTurn, SessionViewResponse } from "../api/types";
import { conversationReading } from "./conversationReading";
import { charToByte } from "../lib/offsets";
import { foldedRanges, unfoldEffect } from "@codemirror/language";

Object.defineProperty(HTMLDialogElement.prototype, "showModal", { configurable: true, value: function (this: HTMLDialogElement) { this.open = true; } });
Object.defineProperty(HTMLDialogElement.prototype, "close", { configurable: true, value: function (this: HTMLDialogElement) { this.open = false; this.dispatchEvent(new Event("close")); } });
afterEach(cleanup);
const turn = (id: string, parent: string | null = null): AgentTurn => ({ id, parent_id: parent, prompt: `Request ${id}`, answer: `Answer ${id}`, status: "ok", error: null, provider: "acp:codex", model: "", created_at: "", usage: null });
const first = turn("a"), live = { ...turn("b", "a"), status: "running" as const, answer: null };
const source = `<hick:session>\n<hick:user turn="a">Request a</hick:user>\n<hick:read file="note.md" lines="1-2"/>\n<hick:assistant>Answer a 📝</hick:assistant>\n</hick:session>\n`;
const start = source.indexOf("<hick:read"), end = source.indexOf("/>", start) + 2;
const data: SessionViewResponse = { path: "sessions/s.md", source, blocks: [], view: { start: null, doc: null, turns: [{ id: "a", parent: null, prompt: first.prompt, answer: first.answer, provider: first.provider, model: "", steps: [], usage: null, session_line: 2 }] },
  links: [{ family: "context", span: [charToByte(source, start), charToByte(source, end)], lines: [3, 3], to: { path: "note.md", lines: [1, 2] }, title: "read" }] };
installMockHandler(async (_method, path) => path.startsWith("/api/sessions/view") ? data : {});
function Harness({ stream = "Writing", reasoning = "Thinking" }: { stream?: string; reasoning?: string }) {
  const [draft, setDraft] = useState("");
  return <ConversationEditor branch={[first, live]} path="sessions/s.md" stamp="a,b" running="b" stream={stream} reasoning={reasoning} draft={draft} onDraft={setDraft} onSend={() => {}} canSend={false} />;
}
it("anchors recorded and draft fences to their exact card lines", async () => {
  const code = "```python\nprint(42)\n```";
  const item = { ...first, prompt: `Question\n\n${code}`, answer: `Answer\n\n${code}` };
  const rendered = render(<ConversationEditor conversationId="workspace" branch={[item]} path={null}
    stamp="a" running={null} stream="" reasoning="" draft={`Retained draft\n\n${code}`} onDraft={() => {}} onSend={() => {}} canSend={false} />);
  await waitFor(() => expect(screen.getAllByRole("button", { name: "Debug python fence on line 3" })).toHaveLength(3));
  const controls = screen.getAllByRole("button", { name: "Debug python fence on line 3" });
  for (const button of controls) {
    const card = button.closest(".conversation-card")!;
    const view = EditorView.findFromDOM(card.querySelector(".cm-editor")!)!;
    const offset = Number(button.closest<HTMLElement>("[data-source-offset]")!.dataset.sourceOffset);
    expect(view.state.doc.lineAt(offset).text).toBe("```python");
    expect(view.state.readOnly).toBe(!card.classList.contains("conversation-card--composer"));
  }
  const composer = EditorView.findFromDOM(rendered.container.querySelector(".conversation-card--composer .cm-editor")!)!;
  expect(composer.state.doc.toString()).toBe(`Retained draft\n\n${code}`);
  expect(rendered.container.querySelector(".editor-ruler")).toBeNull();
});
it("opens at the editable response and can return there without rewriting the conversation", async () => {
  const props = { branch: [], path: null, running: null, stream: "", reasoning: "", draft: "My draft", onDraft: () => {}, onSend: () => {}, canSend: true, stamp: "" };
  const rendered = render(<ConversationEditor {...props} />);
  const host = await screen.findByRole("textbox", { name: "Agent conversation and response" });
  const view = EditorView.findFromDOM(host)!;
  await waitFor(() => expect(view.state.selection.main.head).toBe(view.state.doc.length));
  expect(view.hasFocus).toBe(true);
  const before = view.state.doc.toString();
  act(() => view.dispatch({ selection: { anchor: 0 } }));
  act(() => focusConversationResponse(rendered.container));
  expect(view.state.selection.main.head).toBe(view.state.doc.length);
  expect(view.state.doc.toString()).toBe(before);
  rendered.rerender(<ConversationEditor {...props} stream="Update" />);
  expect(view.state.doc.sliceString(view.state.field(responseStart))).toBe("My draft");
});
it("gives every message a protected buffer and keeps the draft independent during streaming", async () => {
  const rendered = render(<Harness />);
  const host = await screen.findByRole("textbox", { name: "Agent conversation and response" });
  const response = EditorView.findFromDOM(host)!;
  await waitFor(() => expect(rendered.container.textContent).toContain("Answer a 📝"));
  const cards = screen.getAllByRole("textbox", { name: "Recorded message", hidden: true });
  expect(cards.length).toBeGreaterThanOrEqual(4);
  const views = cards.map(card => EditorView.findFromDOM(card)!);
  expect(new Set(views).size).toBe(cards.length);
  for (const view of views) {
    expect(view.state.readOnly).toBe(true);
    const before = view.state.doc.toString();
    act(() => view.dispatch({ changes: { from: 0, to: 5, insert: "erase" }, userEvent: "input.type" }));
    act(() => view.dispatch({ changes: { from: view.state.doc.length, insert: "widget write" } }));
    act(() => { undo(view); });
    expect(view.state.doc.toString()).toBe(before);
  }
  act(() => response.dispatch({ changes: { from: 0, insert: "My response\nsecond line" }, userEvent: "input.type" }));
  const answer = views.find(view => view.state.doc.toString().includes("Answer a 📝"))!;
  rendered.rerender(<Harness stream="Writing more now" />);
  await waitFor(() => expect(rendered.container.textContent).toContain("Writing more now"));
  expect(response.state.doc.toString()).toBe("My response\nsecond line");
  expect(EditorView.findFromDOM(answer.dom)).toBe(answer);
  expect(rendered.container.querySelector(".conversation-card--reasoning")).toBeTruthy();
  expect(lensSources().some(lens => lens.path === data.path && lens.links.some(link => link.to.path === "note.md"))).toBe(true);
  // Separate histories: undoing the draft cannot touch recorded speech.
  const before = answer.state.doc.toString();
  act(() => { undo(response); });
  expect(answer.state.doc.toString()).toBe(before);
});
it("submits only with the send shortcut; ordinary Enter remains multiline editing", async () => {
  const send = vi.fn();
  const props = { branch: [], path: null, running: null, stream: "", reasoning: "", draft: "Hello", onDraft: () => {}, onSend: send, canSend: true, stamp: "" };
  render(<ConversationEditor {...props} />);
  const host = await screen.findByRole("textbox", { name: "Agent conversation and response" });
  const view = EditorView.findFromDOM(host)!;
  act(() => view.dispatch({ selection: { anchor: view.state.doc.length } }));
  view.focus();
  fireEvent.keyDown(host, { key: "Enter", code: "Enter" });
  expect(send).not.toHaveBeenCalled();
  fireEvent.keyDown(host, { key: "Enter", code: "Enter", ctrlKey: true });
  expect(send).toHaveBeenCalledTimes(1);
});


describe("composer dictation", () => {
  class Recognition {
    static instances: Recognition[] = [];
    continuous = false; interimResults = false; lang = "";
    onstart: (() => void) | null = null;
    onend: (() => void) | null = null;
    onerror: ((event: { error: string }) => void) | null = null;
    onresult: ((event: { results: { isFinal: boolean; 0: { transcript: string } }[] }) => void) | null = null;
    start = vi.fn(); stop = vi.fn(); abort = vi.fn();
    constructor() { Recognition.instances.push(this); }
    result(text: string, isFinal: boolean) { this.onresult?.({ results: [{ isFinal, 0: { transcript: text } }] }); }
  }
  afterEach(() => { cleanup(); vi.unstubAllGlobals(); vi.useRealTimers(); Recognition.instances = []; });
  function Draft({ scope = "one", cancel }: { scope?: string; cancel?: { current: (() => void) | null } }) {
    const [draft, setDraft] = useState("Before after");
    return <ConversationEditor branch={[]} path={null} stamp="" running={null} stream="" reasoning="" draft={draft}
      onDraft={setDraft} onSend={sent} canSend dictationScope={scope} cancelDictation={cancel} />;
  }
  const sent = vi.fn();
  async function setup(cancel?: { current: (() => void) | null }) {
    sent.mockClear(); vi.stubGlobal("SpeechRecognition", Recognition);
    const rendered = render(<Draft cancel={cancel} />);
    const host = await screen.findByRole("textbox", { name: "Agent conversation and response" });
    return { ...rendered, host, view: EditorView.findFromDOM(host)! };
  }
  it("inserts finalized speech at the live caret, leaves interim speech out, and preserves undo", async () => {
    const { view, host } = await setup();
    fireEvent.click(screen.getByRole("button", { name: "Dictate" }));
    const speech = Recognition.instances.at(-1)!;
    expect(speech.start).toHaveBeenCalledOnce();
    expect(speech.continuous && speech.interimResults).toBe(true);
    act(() => speech.result("uncertain words", false));
    expect(view.state.doc.toString()).toBe("Before after");
    expect(screen.getByLabelText("Dictation status").textContent).toBe("uncertain words");
    // Typing and moving the caret while recognition is pending remain authoritative.
    act(() => view.dispatch({ changes: { from: 0, insert: "Typed " }, selection: { anchor: 12 }, userEvent: "input.type" }));
    act(() => speech.result("spoken", true));
    expect(view.state.doc.toString()).toBe("Typed Before spoken after");
    act(() => speech.result("spoken", true));
    expect(view.state.doc.toString()).toBe("Typed Before spoken after");
    fireEvent.keyDown(host, { key: "Enter", code: "Enter", ctrlKey: true });
    expect(sent).not.toHaveBeenCalled();
    act(() => { undo(view); });
    expect(view.state.doc.toString()).toBe("Typed Before after");
  });
  it("waits for the last result on Stop and never sends speech automatically", async () => {
    const { view } = await setup();
    fireEvent.click(screen.getByRole("button", { name: "Dictate" }));
    const speech = Recognition.instances.at(-1)!;
    expect((screen.getByRole("button", { name: "Send" }) as HTMLButtonElement).disabled).toBe(true);
    fireEvent.click(screen.getByRole("button", { name: "Stop dictation" }));
    expect(speech.stop).toHaveBeenCalledOnce();
    act(() => speech.result("last words", true));
    expect(view.state.doc.toString()).toBe("Before after last words");
    expect((screen.getByRole("button", { name: "Send" }) as HTMLButtonElement).disabled).toBe(true);
    act(() => speech.onend?.());
    expect(speech.abort).not.toHaveBeenCalled();
    expect((screen.getByRole("button", { name: "Send" }) as HTMLButtonElement).disabled).toBe(false);
    expect(sent).not.toHaveBeenCalled();
    fireEvent.click(screen.getByRole("button", { name: "Send" }));
    expect(sent).toHaveBeenCalledOnce();
  });
  it("aborts navigation and unmount, rejecting even a previously queued callback", async () => {
    const rendered = await setup();
    fireEvent.click(screen.getByRole("button", { name: "Dictate" }));
    const speech = Recognition.instances.at(-1)!, queued = speech.onresult!;
    rendered.rerender(<Draft scope="two" />);
    expect(speech.abort).toHaveBeenCalledOnce();
    expect(speech.onresult).toBeNull();
    act(() => queued({ results: [{ isFinal: true, 0: { transcript: "obsolete" } }] }));
    expect(rendered.view.state.doc.toString()).toBe("Before after");
    fireEvent.click(screen.getByRole("button", { name: "Dictate" }));
    const second = Recognition.instances.at(-1)!;
    rendered.unmount();
    expect(second.abort).toHaveBeenCalledOnce();
  });
  it("degrades without recognition and handles permission denial without losing the draft", async () => {
    vi.stubGlobal("SpeechRecognition", undefined); vi.stubGlobal("webkitSpeechRecognition", undefined);
    render(<Draft />);
    fireEvent.click(screen.getByRole("button", { name: "Dictate" }));
    expect(screen.getByLabelText("Dictation status").textContent).toContain("Use your system's dictation");
    vi.stubGlobal("webkitSpeechRecognition", Recognition);
    fireEvent.click(screen.getByRole("button", { name: "Dictate" }));
    const speech = Recognition.instances.at(-1)!;
    act(() => speech.onerror?.({ error: "not-allowed" }));
    expect(speech.abort).toHaveBeenCalledOnce();
    expect(screen.getByLabelText("Dictation status").textContent).toContain("Allow access");
    expect(screen.getByRole("textbox", { name: "Agent conversation and response" }).textContent).toContain("Before after");
    expect(screen.getByRole("button", { name: "Dictate" })).toBeTruthy();
  });
  it("cancels synchronously on discard before a queued final can restore discarded text", async () => {
    const cancel: { current: (() => void) | null } = { current: null };
    const { view } = await setup(cancel);
    fireEvent.click(screen.getByRole("button", { name: "Dictate" }));
    const speech = Recognition.instances.at(-1)!, queued = speech.onresult!;
    act(() => { cancel.current?.(); view.dispatch({ changes: { from: 0, to: view.state.doc.length, insert: "" } }); });
    act(() => queued({ results: [{ isFinal: true, 0: { transcript: "discarded speech" } }] }));
    expect(speech.abort).toHaveBeenCalledOnce();
    expect(view.state.doc.toString()).toBe("");
  });
  it("bounds a stalled Stop and rejects its late final result", async () => {
    const { view } = await setup();
    vi.useFakeTimers();
    fireEvent.click(screen.getByRole("button", { name: "Dictate" }));
    const speech = Recognition.instances.at(-1)!, queued = speech.onresult!;
    fireEvent.click(screen.getByRole("button", { name: "Stop dictation" }));
    act(() => { vi.advanceTimersByTime(5000); });
    expect(speech.abort).toHaveBeenCalledOnce();
    expect(screen.getByLabelText("Dictation status").textContent).toContain("too long");
    act(() => queued({ results: [{ isFinal: true, 0: { transcript: "too late" } }] }));
    expect(view.state.doc.toString()).toBe("Before after");
  });
});
it("keeps the final construction beside its own turn before the independent composer", async () => {
  const second = turn("b", "a");
  const props = { branch: [first, second], path: null, running: null, stream: "", reasoning: "", draft: "## My response", onDraft: () => {}, onSend: () => {}, canSend: true, stamp: "" };
  const rendered = render(<ConversationEditor {...props} renderFinal={item => <p>Construction {item.id}</p>} />);
  const cards = screen.getAllByRole("region", { name: "Final construction" });
  expect(cards).toHaveLength(2);
  const reviews = rendered.container.querySelectorAll<HTMLDetailsElement>(".conversation-review");
  expect(reviews).toHaveLength(2);
  expect([...reviews].every(review => !review.open)).toBe(true);
  fireEvent.click(reviews[0].querySelector("summary")!);
  expect(screen.getByText("Construction a")).toBeTruthy();
  expect(cards[0].closest("[data-turn]")?.getAttribute("data-turn")).toBe("a");
  expect(cards[1].closest("[data-turn]")?.getAttribute("data-turn")).toBe("b");
  expect(rendered.container.lastElementChild?.lastElementChild?.getAttribute("aria-label")).toBe("Your response");
  expect(screen.getByRole("textbox", { name: "Agent conversation and response" }).textContent).toContain("My response");
});

it("places Send after the multiline draft without adding bytes, and disables an empty draft", async () => {
  const send = vi.fn();
  const props = { branch: [], path: null, running: null, stream: "", reasoning: "", draft: "Hello\nthere", onDraft: () => {}, onSend: send, canSend: true, stamp: "" };
  const rendered = render(<ConversationEditor {...props} />);
  const host = await screen.findByRole("textbox", { name: "Agent conversation and response" });
  const view = EditorView.findFromDOM(host)!;
  const button = await screen.findByRole("button", { name: "Send" });
  expect(button.closest(".cm-line")).toBeNull();
  expect(view.contentDOM.textContent).toContain("there");
  expect(view.state.doc.sliceString(view.state.field(responseStart))).toBe("Hello\nthere");
  fireEvent.click(button);
  expect(send).toHaveBeenCalledTimes(1);
  rendered.rerender(<ConversationEditor {...props} draft="" />);
  await waitFor(() => expect((screen.getByRole("button", { name: "Send" }) as HTMLButtonElement).disabled).toBe(true));
});
it("follows growing responses, pauses when scrolling upward, and resumes on sending", async () => {
  const props = { branch: [live], path: null, running: "b", stream: "Writing", reasoning: "", draft: "", onDraft: () => {}, onSend: () => {}, canSend: false, stamp: "" };
  const rendered = render(<div className="chat-log"><ConversationEditor {...props} /></div>);
  const log = rendered.container.firstElementChild as HTMLElement;
  Object.defineProperties(log, { scrollHeight: { configurable: true, value: 1000 }, clientHeight: { value: 200 } });
  await waitFor(() => expect(log.scrollTop).toBe(1000));
  log.scrollTop = 800; fireEvent.scroll(log);
  log.scrollTop = 400; fireEvent.scroll(log);
  Object.defineProperty(log, "scrollHeight", { value: 1200 });
  rendered.rerender(<div className="chat-log"><ConversationEditor {...props} stream="Writing more" /></div>);
  await act(async () => { await new Promise(resolve => requestAnimationFrame(resolve)); });
  expect(log.scrollTop).toBe(400);
  rendered.rerender(<div className="chat-log"><ConversationEditor {...props} sending /></div>);
  await waitFor(() => expect(log.scrollTop).toBe(1200));
});
it("reads only the selected branch and remaps recorded Unicode links without claiming live evidence", () => {
  const other = turn("alternative", "a");
  const fixture = { ...data, source: data.source.replace("</hick:session>", '<hick:user turn="alternative">OTHER BRANCH</hick:user>\n<hick:assistant>other</hick:assistant>\n</hick:session>'),
    view: { ...data.view, turns: [...data.view.turns, { ...data.view.turns[0], id: other.id, session_line: 5 }] } };
  const reading = conversationReading(fixture, [first, live], "b", "Live words", "");
  expect(reading.source).not.toContain("OTHER BRANCH");
  expect(reading.source).toContain("Live words");
  expect(reading.links).toHaveLength(1);
  expect(reading.source.slice(...reading.links[0].span)).toBe(source.slice(start, end));
});

it("folds newly arriving context with native editor folds and refreshes its receipts on unfold", async () => {
  const contextSource = '<hick:session>\n<hick:user turn="a">Request a</hick:user>\n<hick:context kind="editor-buffers">\nSnapshot 📝\n</hick:context>\n<hick:assistant>Answer a</hick:assistant>\n</hick:session>\n';
  const from = contextSource.indexOf("<hick:context"), to = contextSource.indexOf("</hick:context>") + 15;
  const contextData = { ...data, source: contextSource, links: [{ ...data.links[0], span: [charToByte(contextSource, from), charToByte(contextSource, to)] as [number, number], lines: [3,5] as [number,number] }] };
  installMockHandler(async (_method, path) => path.startsWith("/api/sessions/view") ? contextData : {});
  const props = { branch: [first], path: data.path, stamp: "a", running: null, stream: "", reasoning: "", draft: "", onDraft: () => {}, onSend: () => {}, canSend: false };
  const rendered = render(<ConversationEditor {...props} />);
  const hosts = await screen.findAllByRole("textbox", { name: "Recorded message" });
  const host = hosts[0];
  const view = EditorView.findFromDOM(host)!;
  await waitFor(() => expect(foldedRanges(view.state).size).toBeGreaterThan(0));
  expect(host.querySelector("details")).toBeNull();
  expect(view.state.doc.toString()).toContain("Snapshot 📝");
  expect(host.textContent).not.toContain("Snapshot 📝");
  await waitFor(() => expect(lensSources().find(lens => lens.view === view)?.links).toHaveLength(0));
  rendered.rerender(<ConversationEditor {...props} showCollapsedLineage />);
  await waitFor(() => expect(lensSources().find(lens => lens.view === view)?.links[0]?.from.lines).toEqual([3,3]));
  const folds: { from: number; to: number }[] = [];
  foldedRanges(view.state).between(0, view.state.doc.length, (from, to) => { folds.push({ from, to }); });
  act(() => view.dispatch({ effects: folds.map(f => unfoldEffect.of(f)) }));
  await waitFor(() => expect(host.textContent).toContain("Snapshot 📝"));
  rendered.rerender(<ConversationEditor {...props} draft="new response" />);
  await waitFor(() => expect(screen.getByRole("textbox", { name: "Agent conversation and response" }).textContent).toContain("new response"));
  expect(foldedRanges(view.state).size).toBe(0);
  expect(lensSources().find(lens => lens.view === view)?.links[0]?.from.lines).toEqual([3,5]);
  installMockHandler(async (_method, path) => path.startsWith("/api/sessions/view") ? data : {});
});

// Contract: .hickory-source/guarantees/authoring/the-editor-keeps-its-space/contract.md
it("shares one conversation search and preserves recorded messages when replacing the draft", async () => {
  const props = { branch: [first], path: null, running: null, stream: "", reasoning: "", draft: "Request draft", onDraft: vi.fn(), onSend: vi.fn(), canSend: true, stamp: "" };
  const rendered = render(<ConversationEditor {...props} />);
  const buttons = await screen.findAllByRole("button", { name: "Search conversation" });
  expect(buttons).toHaveLength(1);
  expect(screen.queryByText("Message agent")).toBeNull();
  expect(screen.queryByText(/Ctrl\/⌘/)).toBeNull();
  const recorded = screen.getAllByRole("textbox", { name: "Recorded message" }).map(node => EditorView.findFromDOM(node)!);
  const before = recorded.map(view => view.state.doc.toString());
  const composer = EditorView.findFromDOM(screen.getByRole("textbox", { name: "Agent conversation and response" }))!;
  const send = rendered.container.querySelector<HTMLButtonElement>(".conversation-send")!;
  expect(send.title).toContain("Enter");
  const selected = composer.state.selection.main;
  fireEvent.click(buttons[0]);
  fireEvent.input(screen.getByRole("searchbox", { name: "Search conversation text" }), { target: { value: "Request" } });
  expect(composer.state.selection.main).toEqual(selected);
  fireEvent.click(screen.getByRole("button", { name: "Previous" }));
  expect(composer.state.sliceDoc(composer.state.selection.main.from, composer.state.selection.main.to)).toBe("Request");
  fireEvent.input(screen.getByRole("textbox", { name: "Replace with" }), { target: { value: "Changed" } });
  fireEvent.click(screen.getByRole("button", { name: "Replace all" }));
  expect(composer.state.doc.toString()).toBe("Changed draft");
  expect(recorded.map(view => view.state.doc.toString())).toEqual(before);
  fireEvent.click(screen.getByRole("button", { name: "Close" }));
  expect(screen.getByRole("textbox", { name: "Agent conversation and response" })).toBe(composer.contentDOM);
  rendered.unmount();
  expect(document.querySelector('dialog[aria-label="Search conversation"]')).toBeNull();
});
