<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/lib/attribution.ts

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-42f83e0db578"></a>
## `apps/web/src/lib/attribution.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Authorship display accepts non-Git providers](../../../../../guarantees/lineage/authorship-display-accepts-non-git-providers/contract.md).

<a id="f-42f83e0db578-TextOrigin"></a>
### `TextOrigin`

<storycode:copy id="f-42f83e0db578-TextOrigin">
import { api, request } from "../api/client";
import { createElement, useEffect, useMemo, useState } from "react";
import { Compartment, StateEffect, Transaction } from "@codemirror/state";
import { Decoration, EditorView } from "@codemirror/view";
import { authoredSource, editorOffset } from "../simple/SourceText";
import type { LineBlame } from "../editor/blameGutter";

export type TextOrigin = "human" | "agent" | "imported" | "unknown";
</storycode:copy>
<a id="f-42f83e0db578-AttributionLine"></a>
### `AttributionLine`

<storycode:copy id="f-42f83e0db578-AttributionLine">
export interface AttributionLine extends LineBlame { text: string; origin?: TextOrigin; provider?: string }
</storycode:copy>
<a id="f-42f83e0db578-AttributionProvider"></a>
### `AttributionProvider`

<storycode:copy id="f-42f83e0db578-AttributionProvider">
export interface AttributionProvider {
  id: string;
  label: string;
  lines(path: string): Promise<readonly AttributionLine[]>;
}
</storycode:copy>
<a id="f-42f83e0db578-git"></a>
### `git`

<storycode:copy id="f-42f83e0db578-git">
const git: AttributionProvider = {
  id: "git", label: "Git blame",
  async lines(path) { return (await api.blame(path)).lines.flatMap(line => typeof line.text === "string" ? [{ ...line, text: line.text, provider: line.provider ?? "Git blame", origin: line.origin ?? "unknown" as const }] : []); },
};
</storycode:copy>
<a id="f-42f83e0db578-provider"></a>
### `provider`

<storycode:copy id="f-42f83e0db578-provider">
let provider = git;
</storycode:copy>
<a id="f-42f83e0db578-ATTRIBUTION_CHANGED"></a>
### `ATTRIBUTION_CHANGED`

<storycode:copy id="f-42f83e0db578-ATTRIBUTION_CHANGED">
export const ATTRIBUTION_CHANGED = "hickory:attribution-changed";
</storycode:copy>
<a id="f-42f83e0db578-installAttributionProvider"></a>
### `installAttributionProvider`

Hosts may supply non-Git attribution. Uninstall restores the prior provider.

<storycode:copy id="f-42f83e0db578-installAttributionProvider">
/** Hosts may supply non-Git attribution. Uninstall restores the prior provider. */
export function installAttributionProvider(next: AttributionProvider): () => void {
  const previous = provider;
  provider = next;
  window.dispatchEvent(new Event(ATTRIBUTION_CHANGED));
  return () => { if (provider === next) { provider = previous; window.dispatchEvent(new Event(ATTRIBUTION_CHANGED)); } };
}
</storycode:copy>
<a id="f-42f83e0db578-attributionProvider"></a>
### `attributionProvider`

<storycode:copy id="f-42f83e0db578-attributionProvider">
export function attributionProvider(): AttributionProvider { return provider; }
</storycode:copy>
<a id="f-42f83e0db578-KEY"></a>
### `KEY`

<storycode:copy id="f-42f83e0db578-KEY">
const KEY = "hickory.authorshipColors";
</storycode:copy>
<a id="f-42f83e0db578-authorshipColors"></a>
### `authorshipColors`

<storycode:copy id="f-42f83e0db578-authorshipColors">
export function authorshipColors(): boolean { return localStorage.getItem(KEY) === "1"; }
</storycode:copy>
<a id="f-42f83e0db578-setAuthorshipColors"></a>
### `setAuthorshipColors`

<storycode:copy id="f-42f83e0db578-setAuthorshipColors">
export function setAuthorshipColors(shown: boolean): void {
  localStorage.setItem(KEY, shown ? "1" : "0");
  window.dispatchEvent(new Event(ATTRIBUTION_CHANGED));
}
</storycode:copy>
<a id="f-42f83e0db578-authorColor"></a>
### `authorColor`

Stable credited-author palette; origin is independent of commit identity.

The recorded reading carries an exact source hash. Keep it scoped to the mounted
path and matching text, so a late server response cannot fade a draft or another
file. CodeMirror's decoration layer changes paint only, preserving the text,
caret and undo history. The status legend uses the same treatment on the agent
count, and each numerator counts its recorded origin independently.

<storycode:copy id="f-42f83e0db578-authorColor">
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
}

export function sourceLineCount(source: string): number {
  let count = 1;
  for (let at = source.indexOf("\n"); at !== -1; at = source.indexOf("\n", at + 1)) count++;
  return count;
}

export async function readRecordedAuthorship(path: string, source: string): Promise<RecordedAuthorship | undefined> {
  const result = await request<{ path: string; authorship?: RecordedAuthorship }>(
    "GET", "/api/blame?recorded_only=true&path=" + encodeURIComponent(path),
  );
  const reading = result?.authorship;
  if (result?.path !== path || !reading || reading.total !== sourceLineCount(source)) return undefined;
  const bytes = new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(source)));
  const hash = Array.from(bytes, byte => byte.toString(16).padStart(2, "0")).join("");
  if (reading.source_hash !== hash || ![reading.human, reading.agent].every(n => Number.isInteger(n) && n >= 0 && n <= reading.total)) return undefined;
  let previous = 0;
  if (!Array.isArray(reading.agent_ranges) || reading.agent_ranges.some(pair => {
    if (!Array.isArray(pair) || pair.length !== 2) return true;
    const [from, to] = pair;
    const valid = Number.isInteger(from) && Number.isInteger(to) && previous <= from && from < to && to <= source.length;
    previous = to;
    return !valid;
  })) return undefined;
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
</storycode:copy>

### Assemble `apps/web/src/lib/attribution.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/lib/attribution.ts"><storycode:paste select="#f-42f83e0db578-TextOrigin"/><storycode:paste select="#f-42f83e0db578-AttributionLine"/><storycode:paste select="#f-42f83e0db578-AttributionProvider"/><storycode:paste select="#f-42f83e0db578-git"/><storycode:paste select="#f-42f83e0db578-provider"/><storycode:paste select="#f-42f83e0db578-ATTRIBUTION_CHANGED"/><storycode:paste select="#f-42f83e0db578-installAttributionProvider"/><storycode:paste select="#f-42f83e0db578-attributionProvider"/><storycode:paste select="#f-42f83e0db578-KEY"/><storycode:paste select="#f-42f83e0db578-authorshipColors"/><storycode:paste select="#f-42f83e0db578-setAuthorshipColors"/><storycode:paste select="#f-42f83e0db578-authorColor"/></storycode:file>

</storycode:doc>
