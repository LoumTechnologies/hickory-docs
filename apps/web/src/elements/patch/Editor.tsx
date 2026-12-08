import { useEffect, useId, useMemo, useRef, useState, type ReactNode } from "react";
import { useUiCommands, useUiRevision } from "../../lib/uiActionBridge";
import { useUiReading } from "../../lib/uiReading";
import { request } from "../../api/client";
import { authoredOffset, authoredReplacement, authoredSource } from "../../simple/SourceText";
import { ComparisonEditor } from "../../components/ComparisonEditor";
import { DiffView } from "../../components/DiffView";
import { parseHickDoc } from "../../editor/hickDoc";
import { materializeProject, regenerateProjectPatch, reverseProjectEdit, type EvaluatedProject } from "../../editor/hickLang";
import { showBlockSource, type RenderedSlot } from "../../editor/rendered";
import type { ComparisonModel } from "../../lib/projectComparison";
import type { SlotContext } from "../types";

function patchPaths(state: EvaluatedProject["local_states"][string]) {
  const all = [...new Set([...state.old, ...state.new].map(entry => entry.path))];
  const changed = all.filter(path => {
    const before = state.old.find(entry => entry.path === path), after = state.new.find(entry => entry.path === path);
    return !before || !after || before.kind !== after.kind || before.executable !== after.executable || before.bytes.join(",") !== after.bytes.join(",");
  });
  return changed.length ? changed : all;
}

type PatchSnapshot = { text: string; revision: number };
export type PatchSourceHost = {
  patchId: string;
  read: () => PatchSnapshot;
  writable: () => boolean;
  prepare: (before: PatchSnapshot, next: string) => () => boolean;
  reveal: () => void;
};
type Props = {
  slot: Pick<RenderedSlot, "at" | "text">;
  cx: Pick<SlotContext, "view" | "docId" | "path" | "capturedProject">;
  host?: PatchSourceHost;
};
export function PatchEditor(props: Props) {
  const { cx, host } = props;
  const owner = useMemo(() => crypto.randomUUID(), [cx.view, cx.docId, cx.path, cx.capturedProject?.entry, cx.capturedProject?.document, host]);
  return <OwnedPatchEditor key={owner} {...props} />;
}
function OwnedPatchEditor({ slot, cx, host }: Props) {
  const callbacks = useMemo(() => crypto.randomUUID(), [cx.capturedProject?.editPatch, cx.capturedProject?.draftPending]);
  const currentCallbacks = useRef(callbacks); currentCallbacks.current = callbacks;
  const mounted = useRef(true);
  useEffect(() => { mounted.current = true; return () => { mounted.current = false; }; }, []);
  const contextRevision = JSON.stringify([cx.capturedProject?.entry, cx.capturedProject?.sources, cx.capturedProject?.input]);
  const authorRevision = useRef({ doc: cx.view?.state.doc, number: 0 });
  const read = () => {
    if (host) return host.read();
    const state = cx.view?.state;
    if (!state) return;
    if (state.doc !== authorRevision.current.doc) {
      authorRevision.current = { doc: state.doc, number: authorRevision.current.number + 1 };
    }
    return { text: authoredSource(state), revision: authorRevision.current.number };
  };
  const writable = () => host?.writable() ?? (!!cx.view && (!cx.view.state.readOnly || !!cx.capturedProject?.editPatch));
  const current = (snapshot: PatchSnapshot) => {
    const latest = read();
    return latest?.text === snapshot.text && latest.revision === snapshot.revision;
  };
  const [capture, setCapture] = useState<{ contextRevision: string; entry: string; sources: Record<string, string>; source: string; snapshot: PatchSnapshot; project: EvaluatedProject; id: string } | null>(null);
  const [path, setPath] = useState("");
  const [side, setSide] = useState<"old" | "new">("new");
  const [draft, setDraft] = useState<ComparisonModel | null>(null);
  const [error, setError] = useState("");
  const [saving, setSaving] = useState(false);
  const [loading, setLoading] = useState(true);
  const [languageNotice, setLanguageNotice] = useState("");
  const draftAssisted = useRef(false);
  const latestDraft = useRef(draft); latestDraft.current = draft;
  const loadGeneration = useRef(0);
  const inspect = async () => {
    const generation = ++loadGeneration.current;
    setError(""); setLoading(true);
    try {
      const snapshot = read();
      if (!snapshot) throw new Error("Open the source editor to inspect this patch.");
      const source = snapshot.text;
      const at = cx.view ? authoredOffset(cx.view.state, slot.at) : undefined;
      const context = cx.capturedProject ? { entry: cx.capturedProject.entry, sources: { ...cx.capturedProject.sources, [cx.capturedProject.document ?? cx.capturedProject.entry]: source } } : cx.docId && cx.docId !== "untitled"
        ? await request<{ entry: string; sources: Record<string, string> }>("POST", `/api/docs/${encodeURIComponent(cx.docId)}/project`, { source })
        : { entry: "project.md", sources: { "project.md": source } };
      const project = materializeProject(context.entry, context.sources, cx.capturedProject?.input);
      const id = parseHickDoc(source).blocks.find(block =>
        block.name === "patch" && (host ? block.attrs.id === host.patchId : block.from === at))?.attrs.id;
      if (!id || !project.local_states[id]) throw new Error("Give this patch an explicit id before editing its constructed code.");
      const state = project.local_states[id];
      const paths = patchPaths(state);
      if (generation !== loadGeneration.current) return;
      if (!current(snapshot)) throw new Error("The source changed while reading this patch. Reload the patch to try again.");
      setCapture({ ...context, source, snapshot, project, id, contextRevision }); setPath(previous => paths.includes(previous) ? previous : paths[0] ?? ""); setDraft(null); draftAssisted.current = false;
      setLanguageNotice("");
    } catch (e) { if (generation === loadGeneration.current) setError(e instanceof Error ? e.message : String(e)); }
    finally { if (generation === loadGeneration.current) setLoading(false); }
  };
  useEffect(() => { void inspect(); return () => { loadGeneration.current++; }; }, [cx.view, cx.docId, cx.capturedProject?.sources, cx.capturedProject?.input, host]);
  useEffect(() => {
    if (capture && !draft && !current(capture.snapshot)) void inspect();
  }, [slot.text]);
  const save = async () => {
    setError("");
    setSaving(true);
    try {
      if (!capture || !draft) return;
      if (contextRevision !== capture.contextRevision) throw Error("The captured project changed. Reload this patch before saving its draft.");
      if (!writable()) throw new Error("This source is read-only. Fork it before editing.");
      if (!current(capture.snapshot)) throw new Error("The document changed elsewhere. This draft is unsaved; reload the patch before editing further.");
      const state = capture.project.local_states[capture.id];
      const text = draft.sources.find(s => s.id === draft[side])!.text;
      const newEntries = state.new.map(e => e.path === path ? { ...e, bytes: [...new TextEncoder().encode(text)], origins: [] } : e);
      if (side === "new" && !newEntries.some(e => e.path === path)) throw new Error("This path is removed by the patch. Edit the patch source to restore it.");
      const input = cx.capturedProject?.input ?? [];
      let sources: Record<string, string>;
      if (side === "old") {
        const file = state.old.find(e => e.path === path);
        if (!file) throw new Error("There is no authored Old construction for this path.");
        const oldText = new TextDecoder("utf-8", { fatal: true }).decode(new Uint8Array(file.bytes));
        // Minimize in Unicode codepoints so an edit never splits a surrogate.
        const a = [...oldText], b = [...text]; let first = 0, suffix = 0;
        while (first < a.length && first < b.length && a[first] === b[first]) first++;
        while (suffix < a.length-first && suffix < b.length-first && a[a.length-1-suffix] === b[b.length-1-suffix]) suffix++;
        const bytes = (s: string) => new TextEncoder().encode(s).length;
        sources = reverseProjectEdit(capture.entry, capture.sources, input, state.old, { path,
          range: [bytes(a.slice(0, first).join("")), bytes(a.slice(0, a.length-suffix).join(""))], replacement: b.slice(first,b.length-suffix).join("") });
      } else sources = regenerateProjectPatch(capture.entry, capture.sources, input, capture.id, newEntries);
      const replacement = sources[cx.capturedProject?.document ?? capture.entry];
      const project = materializeProject(capture.entry, sources, input);
      const view = cx.view;
      const transaction = view && authoredReplacement(view.state, replacement);
      const write = host ? host.prepare(capture.snapshot, replacement) : () => {
        if (!view || !transaction) return false;
        view.dispatch({ ...transaction, ...(!cx.capturedProject?.editPatch ? {
          userEvent: draftAssisted.current ? "input.uiAgentProjectPatch" : "input.project-patch",
        } : {}) });
        return true;
      };
      if (cx.capturedProject?.editPatch) {
        cx.capturedProject.editPatch(sources);
        cx.capturedProject.draftPending?.(capture.id, false);
      }
      if (!cx.capturedProject?.editPatch && Object.keys(sources).some(p => p !== capture.entry && sources[p] !== capture.sources[p])) {
        if (!cx.docId) throw new Error("Open the project in its native workspace to publish contributing source edits.");
        const completed = materializeProject(capture.entry,sources).new;
        const entries=Object.fromEntries(completed.map(e=>[e.path,{bytes:e.bytes,kind:e.kind === "file" ? "File" : "Symlink",executable:e.executable,origins:e.origins ?? []}]));
        await request("POST",`/api/docs/${encodeURIComponent(cx.docId)}/project/apply`,{baseline:capture.sources,documents:sources,expected:{entries}});
      }
      if (!mounted.current || currentCallbacks.current !== callbacks) return;
      if (!current(capture.snapshot)) throw new Error("The document changed during saving. This draft is unsaved; reload the patch.");
      if (!write()) throw new Error("The document did not accept the regenerated patch. The draft is unsaved.");
      const snapshot = read();
      if (snapshot?.text !== replacement) throw new Error("The regenerated patch differs from the editor text. The draft is unsaved.");
      setCapture({ ...capture, sources, source: replacement, snapshot, project });
      if (latestDraft.current === draft) { setDraft(null); draftAssisted.current = false; }
    } catch (e) { if (mounted.current) setError(e instanceof Error ? e.message : String(e)); }
    finally { if (mounted.current) setSaving(false); }
  };
  useEffect(() => {
    if (!draft || saving || error || !writable()) return;
    const timer = window.setTimeout(() => void save(), 400);
    return () => window.clearTimeout(timer);
  }, [draft, saving, capture, error]);
  let model: ComparisonModel | null = null;
  if (capture && path) {
    const state = capture.project.local_states[capture.id];
    const decode = (entries: typeof state.old) => {
      const entry = entries.find(e => e.path === path);
      if (!entry) return "";
      if (entry.kind !== "file") throw new Error("Symlink entries have no editable code pane.");
      return new TextDecoder("utf-8", { fatal: true }).decode(new Uint8Array(entry.bytes));
    };
    try {
      const filesystemOnly = cx.capturedProject?.filesystemOnly;
      const editorAddress = (path: string) => path.startsWith("__hickory_editor_buffers__/");
      const tools = cx.capturedProject?.tools !== false && (!filesystemOnly || !editorAddress(path));
      // Editor addresses stay in replay. Native tools receive only the complete
      // captured filesystem; a buffer is never disguised as a disk file.
      const nativeTree = (entries: typeof state.old) => filesystemOnly ? entries.filter(e => !editorAddress(e.path)) : entries;
      model = draft ?? { sources: [
        { id: "old", label: "Before this patch", kind: "authored", target: capture.entry, text: decode(state.old), project: tools ? nativeTree(capture.project.old) : undefined, versions: tools ? capture.project.versions.map(nativeTree) : undefined, local: nativeTree(state.old), debugSurface: cx.view && tools && !filesystemOnly ? { view: cx.view, entry: cx.capturedProject?.document ?? capture.entry, source: capture.source, path: cx.path ?? undefined } : undefined },
        { id: "new", label: "After this patch", kind: "authored", target: capture.entry, text: decode(state.new), project: tools ? nativeTree(capture.project.new) : undefined, versions: tools ? capture.project.versions.map(nativeTree) : undefined, local: nativeTree(state.new), debugSurface: cx.view && tools && !filesystemOnly ? { view: cx.view, entry: cx.capturedProject?.document ?? capture.entry, source: capture.source, path: cx.path ?? undefined } : undefined },
      ], old: "old", new: "new", policy: cx.capturedProject?.editPatch ? cx.capturedProject.activePatch && cx.capturedProject.activePatch !== capture.id ? "neither" : "new" : side, evidence: "unverified" };
    } catch { /* The explicit diagnostic below leaves binary source intact. */ }
  }
  const parent = `patch-editor:${useId()}`;
  const revision = useUiRevision(() => [callbacks, contextRevision, cx.docId, cx.path, slot.at, slot.text, capture?.source, path, side, draft, saving, loading, error, read(), writable(), cx.capturedProject?.activePatch]);
  const selectSide = (next: "old" | "new") => { setSide(next); setDraft(null); setLanguageNotice(""); };
  const selectPath = (next: string) => { setPath(next); setDraft(null); setLanguageNotice(""); };
  const editSource = () => {
    if (host) host.reveal();
    else if (cx.view && !cx.view.state.readOnly) cx.view.dispatch({ effects: showBlockSource.of(slot.at) });
  };
  const reload = async () => { cx.capturedProject?.draftPending?.(capture?.id ?? "", false); await inspect(); };
  useUiReading("project patch editor status", { document: cx.path ?? null, patch: capture?.id ?? null, path, side, loading, saving, error: error || null,
    unsaved_draft: !!draft, readonly: !writable(),
    scope: "Current patch editor controls. Comparison panes own source reading/editing. Edits automatically check downstream patches; up-to-date does not attest execution." });
  useUiCommands([
    ...(!loading && !capture && (host || (cx.view && !cx.view.state.readOnly)) ? [{ key: `${parent}:source`, command: { label: "Edit patch source", parent, subject: parent, parameters: {}, prerequisites: [],
      read: () => ({ revision: revision(), enabled: true }), execute: async () => { editSource(); return { status: "completed" as const, value: { source_view_requested: true, source_changed: false } }; } } }] : []),
    ...(error ? [{ key: `${parent}:reload`, command: { label: `Reload patch${draft ? " and discard draft" : ""}`, parent, subject: parent, parameters: {}, prerequisites: ["Discards this patch editor's unsaved comparison draft"],
      read: () => ({ revision: revision(), enabled: !saving && !loading }), execute: async () => { await reload(); return { status: "completed" as const, value: { inspection_requested: true, source_written: false, scope: "Inspect current patch status for the actual read outcome" } }; } } }] : []),
  ]);
  return <section aria-label="Project patch editor">
    {loading && <p className="muted">Loading patch code…</p>}
    {!loading && !capture && <>
      <DiffView path="Project patch" diff={slot.text.replace(/^\r?\n/, "")} binary={false} staged={false} label="New · completed project; Old · scope input" />
      {(host || (cx.view && !cx.view.state.readOnly)) && <button className="btn" onClick={editSource}>Edit patch source</button>}
    </>}
    {error && <p role="alert">{error}</p>}
    {capture && <>
      {model ? <ComparisonEditor path={path} model={model} compact patchLanguage={cx.capturedProject?.tools === false ? undefined : {
        current: () => mounted.current && currentCallbacks.current === callbacks && !saving && !loading &&
          contextRevision === capture.contextRevision && current(capture.snapshot) && writable(),
        notice: setLanguageNotice,
      }} onChange={loading || contextRevision !== capture.contextRevision || !writable() ? undefined : (value, assisted) => { draftAssisted.current ||= !!assisted; setError(""); cx.capturedProject?.draftPending?.(capture.id, true); setDraft(value); }} options={<PatchOptions paths={patchPaths(capture.project.local_states[capture.id])} path={path} side={side} disabled={!!draft || saving || loading || contextRevision !== capture.contextRevision} allowSide={!cx.capturedProject?.editPatch} onPath={selectPath} onSide={selectSide} revision={revision}>
      <p>{path} · {!writable() ? "read-only" : saving ? "Checking…" : draft ? "Unsaved draft" : "Up to date"}</p>
      {languageNotice && <p role="status">{languageNotice}</p>}
      {!cx.capturedProject?.editPatch && <label>Editable side <select disabled={!!draft || saving || loading || contextRevision !== capture.contextRevision} title={!!draft ? "Save or discard the current patch draft before switching its target." : saving ? "A save is in progress." : loading ? "Wait for the current reading to load." : contextRevision !== capture.contextRevision ? "The patch context changed. Reload it first." : undefined} value={side} onChange={e => selectSide(e.target.value as "old" | "new")}><option value="new">New</option><option value="old">Old · authored predecessor</option></select></label>}
      <label>File <select disabled={!!draft || saving || loading || contextRevision !== capture.contextRevision} title={!!draft ? "Save or discard the current patch draft before switching its target." : saving ? "A save is in progress." : loading ? "Wait for the current reading to load." : contextRevision !== capture.contextRevision ? "The patch context changed. Reload it first." : undefined} value={path} onChange={e => selectPath(e.target.value)}>
        {patchPaths(capture.project.local_states[capture.id]).map(p => <option key={p}>{p}</option>)}
      </select></label>
      <p className="muted">Edits save automatically after checking later patches. Debugging uses the latest project containing exactly the code shown.</p>
      </PatchOptions>} /> : <p role="alert">This entry is binary or a symlink. Edit its explicit entry construction.</p>}
    </>}
    {error && <button className="btn" onClick={() => void reload()} disabled={saving || loading} title={saving ? "A save is in progress." : loading ? "Wait for the current reading to load." : undefined}>Reload patch{draft ? " and discard draft" : ""}</button>}
  </section>;
}

/** Mounted inside the comparison options disclosure, so hidden choices retire. */
function PatchOptions({ paths, path, side, disabled, allowSide, onPath, onSide, revision, children }: {
  paths: string[]; path: string; side: "old" | "new"; disabled: boolean; allowSide: boolean;
  onPath: (path: string) => void; onSide: (side: "old" | "new") => void; revision: () => string; children: ReactNode;
}) {
  const parent = `patch-options:${useId()}`;
  useUiReading("constructed patch choices", { paths, path, side, disabled, allow_side_selection: allowSide });
  useUiCommands([
    { key: `${parent}:path`, command: { label: "Select constructed patch file", parent, subject: parent,
      parameters: { path: { type: "string", maxLength: 8192, choices: paths } }, prerequisites: [],
      read: () => ({ revision: revision(), enabled: !disabled }), execute: async args => { onPath(args.path as string); return { status: "completed", value: { path_selected: args.path } }; } } },
    ...(allowSide ? [{ key: `${parent}:side`, command: { label: "Select constructed patch editable side", parent, subject: parent,
      parameters: { side: { type: "string" as const, maxLength: 3, choices: ["old", "new"] } }, prerequisites: [],
      read: () => ({ revision: revision(), enabled: !disabled }), execute: async (args: Record<string, import("../../lib/uiActions").UiValue>) => { onSide(args.side as "old" | "new"); return { status: "completed" as const, value: { side_selected: args.side } }; } } }] : []),
  ]);
  return <>{children}</>;
}
