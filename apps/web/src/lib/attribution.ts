import { api, request } from "../api/client";
import { createElement, useEffect, useMemo, useState } from "react";
import { Compartment, StateEffect, Transaction } from "@codemirror/state";
import { Decoration, EditorView } from "@codemirror/view";
import { authoredSource, editorOffset } from "../simple/SourceText";
import type { LineBlame } from "../editor/blameGutter";

export type TextOrigin = "human" | "agent" | "imported" | "unknown";
export interface AttributionLine extends LineBlame { text: string; origin?: TextOrigin; provider?: string }
export interface AttributionProvider {
  id: string;
  label: string;
  lines(path: string): Promise<readonly AttributionLine[]>;
}
const git: AttributionProvider = {
  id: "git", label: "Git blame",
  async lines(path) { return (await api.blame(path)).lines.flatMap(line => typeof line.text === "string" ? [{ ...line, text: line.text, provider: line.provider ?? "Git blame", origin: line.origin ?? "unknown" as const }] : []); },
};
let provider = git;
export const ATTRIBUTION_CHANGED = "hickory:attribution-changed";
/** Hosts may supply non-Git attribution. Uninstall restores the prior provider. */
export function installAttributionProvider(next: AttributionProvider): () => void {
  const previous = provider;
  provider = next;
  window.dispatchEvent(new Event(ATTRIBUTION_CHANGED));
  return () => { if (provider === next) { provider = previous; window.dispatchEvent(new Event(ATTRIBUTION_CHANGED)); } };
}
export function attributionProvider(): AttributionProvider { return provider; }
const KEY = "hickory.authorshipColors";
export function authorshipColors(): boolean { return localStorage.getItem(KEY) === "1"; }
export function setAuthorshipColors(shown: boolean): void {
  localStorage.setItem(KEY, shown ? "1" : "0");
  window.dispatchEvent(new Event(ATTRIBUTION_CHANGED));
}
/** Stable credited-author palette; origin is independent of commit identity. */
export function authorColor(author: string): number {
  let hash = 0;
  for (const char of author) hash = (hash * 31 + char.charCodeAt(0)) | 0;
  return Math.abs(hash % 6);
}

export interface RecordedAuthorship {
  source_hash: string;
  total: number;
  human: number;
  agent: number;
  agent_ranges: [number, number][];
  instruction_trace?: RecordedInstructionTrace[];
}

export interface RecordedPrompt {
  session: string;
  turn: string | null;
  session_line: number;
  start_byte: number;
  end_byte: number;
  element_sha256: string;
  sha256: string;
}

export interface RecordedInstructionTrace {
  session: string;
  write_line: number;
  lines: [number, number];
  immediate_prompt: RecordedPrompt | null;
  branch_prompt: RecordedPrompt | null;
  originating_goal: RecordedPrompt | null;
  ambiguous: boolean;
}

async function digestBytes(bytes: Uint8Array<ArrayBuffer>): Promise<string> {
  const hash = new Uint8Array(await crypto.subtle.digest("SHA-256", bytes));
  return Array.from(hash, byte => byte.toString(16).padStart(2, "0")).join("");
}

export async function matchesRecordedPrompt(source: string, prompt: RecordedPrompt): Promise<boolean> {
  const bytes = new TextEncoder().encode(source);
  if (!validPrompt(prompt) || prompt.end_byte > bytes.length) return false;
  const before = new TextDecoder().decode(bytes.subarray(0, prompt.start_byte));
  return sourceLineCount(before) === prompt.session_line
    && await digestBytes(bytes.slice(prompt.start_byte, prompt.end_byte)) === prompt.element_sha256;
}

function validPrompt(prompt: RecordedPrompt): boolean {
  return !!prompt && validSessionPath(prompt.session)
    && Number.isSafeInteger(prompt.session_line) && prompt.session_line >= 1
    && Number.isSafeInteger(prompt.start_byte) && prompt.start_byte >= 0
    && Number.isSafeInteger(prompt.end_byte) && prompt.end_byte > prompt.start_byte
    && typeof prompt.element_sha256 === "string" && /^[0-9a-f]{64}$/.test(prompt.element_sha256);
}

function validSessionPath(path: string): boolean {
  return typeof path === "string" && !/[\\\\:\u0000-\u001f]/.test(path)
    && path.split("/").every(part => part !== "" && part !== "." && part !== "..");
}

function validTrace(trace: RecordedInstructionTrace, total: number): boolean {
  return !!trace && validSessionPath(trace.session)
    && Number.isSafeInteger(trace.write_line) && trace.write_line >= 1
    && Array.isArray(trace.lines) && trace.lines.length === 2
    && trace.lines.every(line => Number.isSafeInteger(line) && line >= 1 && line <= total)
    && trace.lines[0] <= trace.lines[1]
    && (trace.immediate_prompt === null || validPrompt(trace.immediate_prompt))
    && (trace.branch_prompt === null || validPrompt(trace.branch_prompt))
    && (trace.originating_goal === null || validPrompt(trace.originating_goal))
    && typeof trace.ambiguous === "boolean";
}

export function sourceLineCount(source: string): number {
  let count = 1;
  for (let at = source.indexOf("\n"); at !== -1; at = source.indexOf("\n", at + 1)) count++;
  return count;
}

export async function readRecordedAuthorship(path: string, source: string, instructionTrace = false): Promise<RecordedAuthorship | undefined> {
  const result = await request<{ path: string; authorship?: RecordedAuthorship }>(
    "GET", "/api/blame?recorded_only=true&path=" + encodeURIComponent(path) + (instructionTrace ? "&instruction_trace=true" : ""),
  );
  const reading = result?.authorship;
  if (result?.path !== path || !reading || reading.total !== sourceLineCount(source)) return undefined;
  const hash = await digestBytes(new TextEncoder().encode(source));
  if (reading.source_hash !== hash || ![reading.human, reading.agent].every(n => Number.isInteger(n) && n >= 0 && n <= reading.total)) return undefined;
  let previous = 0;
  if (!Array.isArray(reading.agent_ranges) || reading.agent_ranges.some(pair => {
    if (!Array.isArray(pair) || pair.length !== 2) return true;
    const [from, to] = pair;
    const valid = Number.isInteger(from) && Number.isInteger(to) && previous <= from && from < to && to <= source.length;
    previous = to;
    return !valid;
  })) return undefined;
  if (instructionTrace && (!Array.isArray(reading.instruction_trace)
    || !reading.instruction_trace.every(trace => validTrace(trace, reading.total)))) return undefined;
  return reading;
}

export function useRecordedAuthorship(path: string | null, source: string, revision?: unknown) {
  const [snapshot, setSnapshot] = useState<{ path: string; source: string; revision: unknown; reading: RecordedAuthorship }>();
  useEffect(() => {
    if (path === null) return;
    let active = true;
    const timer = window.setTimeout(() => {
      void readRecordedAuthorship(path, source).then(reading => {
        if (active) setSnapshot(reading ? { path, source, revision, reading } : undefined);
      }).catch(() => { if (active) setSnapshot(undefined); });
    }, 180);
    return () => { active = false; window.clearTimeout(timer); };
  }, [path, source, revision]);
  return snapshot?.path === path && snapshot.source === source && snapshot.revision === revision
    ? snapshot.reading : undefined;
}

const authoredFade = 0.76;
const paintLayers = new WeakMap<EditorView, Compartment>();
const agentMark = Decoration.mark({ class: "cm-recorded-agent-text" });
const fadeTheme = EditorView.baseTheme({
  ".cm-recorded-agent-text": { opacity: String(authoredFade) },
  "@media (forced-colors: active)": { ".cm-recorded-agent-text": { opacity: "1" } },
});

export function useAuthorshipPaint(view: EditorView | null, reading: RecordedAuthorship | undefined, source: string) {
  useEffect(() => {
    if (!view || !reading?.agent_ranges.length || authoredSource(view.state) !== source) return;
    const existing = paintLayers.get(view);
    const layer = existing ?? new Compartment();
    const marks = Decoration.set(reading.agent_ranges.flatMap(([from, to]) => {
      const start = editorOffset(view.state, from), end = editorOffset(view.state, to);
      return start < end ? [agentMark.range(start, end)] : [];
    }));
    const snapshot = view.state.doc;
    const paint = [fadeTheme, EditorView.decorations.of(current => current.state.doc === snapshot ? marks : Decoration.none)];
    view.dispatch({ effects: existing ? layer.reconfigure(paint) : StateEffect.appendConfig.of(layer.of(paint)) });
    paintLayers.set(view, layer);
    return () => { view.dispatch({ effects: layer.reconfigure([]) }); };
  }, [view, reading, source]);
}

export function AuthorshipLegend({ source, reading }: { source: string; reading?: RecordedAuthorship }) {
  const total = useMemo(() => reading?.total ?? sourceLineCount(source), [reading, source]);
  const human = reading?.human ?? 0;
  const agent = reading?.agent ?? 0;
  return createElement("span", {
    "aria-label": "Recorded authorship",
    title: "Recorded contributions. A mixed line counts toward both totals. Lines without evidence count toward neither.",
    style: { display: "inline-flex", flexWrap: "wrap", columnGap: "8px" },
  },
  createElement("span", null, `${human}/${total} lines human authored`),
  createElement("span", { style: { opacity: authoredFade } }, `${agent}/${total} lines AI authored`));
}

// The full web editor keeps its buffer in CodeMirror. Observe source changes
// without turning a selection or decoration transaction into a new reading.
const sourceObservers = new WeakMap<EditorView, Compartment>();
export function usePaneAuthorship(view: EditorView | null, path: string | null) {
  const [source, setSource] = useState("");
  const [saved, setSaved] = useState("");
  useEffect(() => {
    if (!view) return;
    const existing = sourceObservers.get(view);
    const layer = existing ?? new Compartment();
    const onSaved = () => {
      const text = authoredSource(view.state);
      setSource(text);
      setSaved(text);
    };
    const listener = EditorView.updateListener.of(update => {
      if (!update.docChanged) return;
      const text = authoredSource(update.state);
      setSource(text);
      // A room can deliver its initial text after the view mounts. The engine
      // hash still decides whether a programmatic update matches saved bytes.
      if (update.transactions.every(transaction => !transaction.annotation(Transaction.userEvent))) setSaved(text);
    });
    view.dispatch({ effects: existing ? layer.reconfigure(listener) : StateEffect.appendConfig.of(layer.of(listener)) });
    sourceObservers.set(view, layer);
    onSaved();
    window.addEventListener("hickory:files-changed", onSaved);
    return () => {
      window.removeEventListener("hickory:files-changed", onSaved);
      view.dispatch({ effects: layer.reconfigure([]) });
    };
  }, [view, path]);
  const reading = useRecordedAuthorship(view && source === saved ? path : null, source);
  useAuthorshipPaint(view, reading, source);
  return { source, reading };
}
