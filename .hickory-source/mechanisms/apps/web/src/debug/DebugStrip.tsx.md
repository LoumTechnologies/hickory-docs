<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/debug/DebugStrip.tsx

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-09306f4ec1a5"></a>
## `apps/web/src/debug/DebugStrip.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Launch the artifact built from the selected compiled project](../../../../../guarantees/debugging/a-compiled-language-launches-what-a-build-produced/contract.md), [Install a supported missing debugger and resume the requested launch](../../../../../guarantees/debugging/a-missing-debugger-is-a-button/contract.md), [An Exception Breakpoint Uses The Adapter's Own Filters](../../../../../guarantees/debugging/an-exception-breakpoint-uses-the-adapters-own-filters/contract.md), [Choose a launch without replacing the editor being read](../../../../../guarantees/debugging/debug-controls-preserve-editor-space/contract.md), [Every Shortcut Is A Setting](../../../../../guarantees/editor-intelligence/every-shortcut-is-a-setting/contract.md).

<a id="f-09306f4ec1a5-frameLabel"></a>
### `frameLabel`

<storycode:copy id="f-09306f4ec1a5-frameLabel">
import { useUiCommands, useUiRevision } from "../lib/uiActionBridge";
import { useUiReading } from "../lib/uiReading";
import type { UiOutcome } from "../lib/uiActions";
import { ObservationReading } from "./ObservationReading";
import {AdapterSourcePanel} from "./AdapterSourcePanel";
import { MoreActions } from "../components/MoreActions";
// The debugger's chrome, dissolved into the block it debugs.
//
// Controls follow the paused line in the right gutter. The editor
// carries almost everything (gutter, paused line, inline values, watches,
// inline eval); this strip is only the verbs, the stack as a combo box, and
// the words for what is happening: starting, running, finished, or why a
// session failed to start.
//
// Every control is gated on what the ADAPTER said it can do. A button that is
// present and silently does nothing is worse than one that is absent, and the
// two backwards controls are the sharp case: most adapters have exactly one.

import { DebugGutterControls, debugViewFocused } from "./DebugRail";
import type { EditorView } from "@codemirror/view";
import { PaneHeaderContent } from "../shell/PaneHeader";
import { bindingOf, formatBinding, isAction } from "../lib/keymap";
import { functionBreakpointName, type FunctionBreakpoint } from "./client";
import { useEffect, useId, useRef, useState, type ReactNode } from "react";
import type { TranscriptEvent } from "../api/types";
import { WatchingTerminal } from "../terminal/WatchingTerminal";
import type { DebugCapabilities, Frame, Step, Variable } from "./client";
import { backwardsControl } from "./client";
import type { Watch } from "./useDebugger";

/**
 * The combo box's line for one frame: who, and where it will return to.
 *
 * A frame in another file of the folder is named by that file and line —
 * it is one the app can open — and only a frame outside the folder (the
 * standard library, an installed package) is "external".
 */
export function frameLabel(frame: Frame): string {
  if (frame.in_document && frame.line !== null && frame.line !== undefined) {
    return `${frame.name} — line ${frame.line + 1}`;
  }
  const inFolder = !!frame.source && !/^([A-Za-z]:)?[\\/]/.test(frame.source);
  if (inFolder && typeof frame.source_line === "number") {
    return `${frame.name} — ${frame.source}:${frame.source_line + 1}`;
  }
  return `${frame.name} — external`;
}

</storycode:copy>
<a id="f-09306f4ec1a5-stepForKey"></a>
### `stepForKey`

The step a function key asks for, or null when the key is not ours.
The keys the old panel's tooltips promised and nothing bound: F5 continue,
F10 over, F11 in, Shift-F11 out. The caller guards WHEN these apply — only
while paused, never with a modifier held (Ctrl-F5 stays the browser's hard
reload), never on an event something else already handled.

<storycode:copy id="f-09306f4ec1a5-stepForKey">
/**
 * The step a function key asks for, or null when the key is not ours.
 *
 * The keys the old panel's tooltips promised and nothing bound: F5 continue,
 * F10 over, F11 in, Shift-F11 out. The caller guards WHEN these apply — only
 * while paused, never with a modifier held (Ctrl-F5 stays the browser's hard
 * reload), never on an event something else already handled.
 */
export function stepForKey(key: string, shift: boolean): Step | null {
  if (key === "F10" && !shift) return "over";
  if (key === "F11") return shift ? "out" : "in";
  return null;
}

</storycode:copy>
<a id="f-09306f4ec1a5-debugKeysActive"></a>
### `debugKeysActive`

Whether the function keys should act at all right now.

<storycode:copy id="f-09306f4ec1a5-debugKeysActive">
/** Whether the function keys should act at all right now. */
export function debugKeysActive(status: DebugStripProps["status"]): boolean {
  // Only while paused: that is the only time a step means anything, and it
  // keeps F5 as the browser's own reload whenever no program is stopped.
  return status === "paused";
}

</storycode:copy>
<a id="f-09306f4ec1a5-installations"></a>
### `installations`

Missing catalogue adapters are a prerequisite of Debug. Share downloads and
resume only the request whose setup is still on screen.

<storycode:copy id="f-09306f4ec1a5-installations">
// Missing catalogue adapters are a prerequisite of Debug. Share downloads and
// resume only the request whose setup is still on screen.
const installations = new Map<string, Promise<void>>();
</storycode:copy>
<a id="f-09306f4ec1a5-setupEditors"></a>
### `setupEditors`

<storycode:copy id="f-09306f4ec1a5-setupEditors">
const setupEditors = new WeakMap<object, string>();
</storycode:copy>
<a id="f-09306f4ec1a5-setupEditorId"></a>
### `setupEditorId`

<storycode:copy id="f-09306f4ec1a5-setupEditorId">
function setupEditorId(view?: EditorView | null) { if (!view) return null; let id = setupEditors.get(view); if (!id) { id = crypto.randomUUID(); setupEditors.set(view, id); } return id; }
</storycode:copy>
<a id="f-09306f4ec1a5-MissingTool"></a>
### `MissingTool`

<storycode:copy id="f-09306f4ec1a5-MissingTool">
function MissingTool({ offer, detail, onInstall, onReady, attempted, sourceIdentity }: {
  offer: { kind: string; language: string };
  detail: string | null;
  onInstall?: (offer: { kind: string; language: string }) => Promise<void>;
  onReady: () => void;
  attempted: Set<string>;
  sourceIdentity: () => string;
}) {
  const parent = `debugger-setup:${useId()}`;
  const [busy, setBusy] = useState(true);
  const [failed, setFailed] = useState<string | null>(null);
  const callbacks = useRef({ onInstall, onReady });
  callbacks.current = { onInstall, onReady };
  const active = useRef(false);
  const attempt = useRef(0);
  const inFlight = useRef(false);
  const currentOffer = useRef(offer); currentOffer.current = offer;
  const currentSource = useRef(sourceIdentity); currentSource.current = sourceIdentity;
  const run = async (signal?: AbortSignal): Promise<UiOutcome> => {
    if (inFlight.current || signal?.aborted) return { status: "unavailable", reason: "Debugger setup is already pending or this request was cancelled" };
    const install = callbacks.current.onInstall;
    if (!install) { setBusy(false); return { status: "unavailable", reason: "This debugger has no automatic installation handler" }; }
    const capturedSource = currentSource.current();
    const id = ++attempt.current;
    inFlight.current = true; setBusy(true); setFailed(null);
    const key = `${offer.kind}:${offer.language}`;
    let pending = installations.get(key);
    if (!pending) {
      pending = Promise.resolve().then(() => install(offer));
      installations.set(key, pending);
      const remove = () => { if (installations.get(key) === pending) installations.delete(key); };
      void pending.then(remove, remove);
    }
    try {
      await pending;
      if (!active.current || attempt.current !== id || signal?.aborted || currentSource.current() !== capturedSource) {
        const reason = "Installation may have completed, but its source/setup owner was dismissed, changed or cancelled; no debugger restart was requested";
        if (active.current && attempt.current === id) setFailed(reason);
        return { status: "unavailable", reason };
      }
      callbacks.current.onReady();
      return { status: "completed", value: { installation_completed: true, debugger_restart_requested: true, running_debuggee: "not established" } };
    } catch (cause) {
      const reason = cause instanceof Error ? cause.message : String(cause);
      if (active.current && attempt.current === id) setFailed(reason);
      return { status: "unavailable", reason };
    } finally {
      if (attempt.current === id) { inFlight.current = false; if (active.current) setBusy(false); }
    }
  };
  useEffect(() => {
    active.current = true;
    const key = `${offer.kind}:${offer.language}`;
    if (attempted.has(key) && !installations.has(key)) {
      setBusy(false);
      setFailed("The debugger is still unavailable. Retry installation to try again.");
    } else {
      attempted.add(key);
      void run();
    }
    return () => { active.current = false; attempt.current++; inFlight.current = false; };
  }, [offer.kind, offer.language]);
  const revision = useUiRevision(() => [offer.kind, offer.language, detail, currentSource.current(), busy, failed, attempt.current, active.current, inFlight.current]);
  useUiReading("debugger setup", { offer, detail, busy, error: failed, attempt: attempt.current, available: !!onInstall, scope: "Installation status; automatic restart is a request, not a running-session witness" });
  const invoke = useUiCommands(failed ? [{ key: parent, command: {
    label: `Retry ${offer.language} debugger installation`, parent, subject: parent, parameters: {}, prerequisites: ["Current failed debugger setup; existing host installer and configured execution policy apply"],
    read: () => ({ revision: revision(), enabled: active.current && !!callbacks.current.onInstall && !busy && !inFlight.current }),
    execute: async (_args, _actor, signal) => run(signal),
  } }] : []);
  const retry = () => { const captured = currentOffer.current; void invoke(parent).catch(cause => { if (active.current && currentOffer.current === captured) setFailed(cause instanceof Error ? cause.message : String(cause)); }); };
  const pretty = offer.language.charAt(0).toUpperCase() + offer.language.slice(1);
  return <span className="debug-strip__missing" role={failed ? "alert" : "status"}>
    <span data-tip={detail ?? undefined}>{busy ? `Installing ${pretty} debugger…` : failed ? `${pretty} debugger installation failed.` : `No ${pretty} debugger on this machine.`}</span>
    {failed && <><span className="debug-strip__error">{failed}</span>
      <button type="button" className="btn debug-strip__install" disabled={busy} title={busy ? "An operation is already in progress." : undefined} onClick={retry}>Retry installation</button></>}
  </span>;
}

</storycode:copy>
<a id="f-09306f4ec1a5-IconButton"></a>
### `IconButton`

One control: a glyph to press, a name for a screen reader, a sentence on
hover. The sentence says what the button DOES rather than repeating its
name — "Step over" twice helps nobody.

<storycode:copy id="f-09306f4ec1a5-IconButton">
/**
 * One control: a glyph to press, a name for a screen reader, a sentence on
 * hover. The sentence says what the button DOES rather than repeating its
 * name — "Step over" twice helps nobody.
 */
function IconButton({
  glyph,
  label,
  hint,
  disabled,
  onClick,
  className,
}: {
  glyph: string;
  label: string;
  hint: string;
  disabled?: boolean;
  onClick: () => void;
  className?: string;
}) {
  return (
    <button
      type="button"
      className={`debug-icon${className ? ` ${className}` : ""}`}
      aria-label={label}
      data-tip={disabled ? "Wait for the debugger thread selection to finish." : `${label} — ${hint}`}
      disabled={disabled}
      onClick={onClick}
    >
      <span aria-hidden="true">{glyph}</span>
    </button>
  );
}

</storycode:copy>
<a id="f-09306f4ec1a5-DebugStripProps"></a>
### `DebugStripProps`

Inline ornaments cannot expose a local whose name never occurs in the visible source. The existing floating options therefore reads the complete selected-frame variables separately, hiding values while their scope is pending or refused and distinguishing a successful empty result. This consumes no editor rows.

<storycode:copy id="f-09306f4ec1a5-DebugStripProps">
export interface DebugStripProps {
  adapterSource?:import("./AdapterSourceReading").AdapterSourceReading;
  readAdapterSource?:(id?:number)=>void;
  readingChanged?: boolean;
  reading?: import("./observations").ObservationReading | null;
  locationActions?: ReactNode;
  editorView?: EditorView | null;
  /** Zero-based line in the displayed editor. */
  pausedLine?: number | null;
  status: "idle" | "starting" | "paused" | "running" | "unconfirmed" | "stopping" | "finished" | "failed";
  /** Which generated file this session is running. */
  program?: string | null;
  launchTarget?: string | null;
  message: string | null;
  /** A tool this machine can fetch, when that is why the session failed. */
  offerInstall?: { kind: string; language: string } | null;
  /** Install the missing adapter. The strip restarts only while still mounted. */
  onInstall?: (offer: { kind: string; language: string }) => Promise<void>;
  capabilities: DebugCapabilities | null;
  frames: Frame[];
  variables?:Variable[];
  query?: (expression: string) => Promise<string | null>;
  completeExpression?: import("./useDebugger").DebugSession["completeExpression"];
  editVariable?: (id: string, value: string) => void;
  setExpression?: (expression: string, value: string) => void;
  variableEditPending?: boolean;
  variableRoots?:import('./DebugValueTree').DebugValueNode[];
  valueNode?:(id:string)=>import('./DebugValueTree').DebugValueNode|null;
  valueHistory?:string[];valueNotice?:string|null;
  expandValue?:(id:string)=>void;collapseValue?:(id:string)=>void;closeValues?:()=>void;
  refreshState?:()=>void;positionSourceBound?:boolean;
  sourceTest?:import('../simple/TestSources').SourceTestDebugProcess|null;
  sourceTestIntent?:import('../simple/TestSources').PreparedSourceTestDebug|null;
  releaseSourceTest?:()=>void;
  launchNotices?:string[];
  breakpointNotice?:string|null;
  breakpointIntentions?:{source:string;marks:import('./client').DebugBreakpoint[];namespace:string|null;hash?:string|null;historical?:boolean}[];
  functionBreakpoints?: import("./useDebugger").FunctionBreakpointControl;
  smartStep?: import("./useDebugger").SmartStepControl;
  disassembly?: import("./useDebugger").DisassemblyControl;
  exceptionInfo?: import("./useDebugger").ExceptionControl;
  modules?: import("./useDebugger").ModuleControl;
  onRunTo?:(line:number,force?:boolean)=>void;onJumpTo?:(line:number)=>void;
  threads?:import("./client").DebugThread[];
  selectedThread?:number|null;
  threadStop?:number|null;
  threadPending?:boolean;
  threadSelecting?:boolean;
  threadMessage?:string|null;
  frameVariablesPending?:boolean;
  frameVariablesMessage?:string|null;
  stackMessage?:string|null;
  historicalFrames?:Frame[];
  observationScope?:import("./observations").ObservationScope|null;
  readThreads?():void;
  selectThread?(id:number):void;
  selectedFrame: number | null;
  watches: Watch[];
  /** The program's exit code once it finished, when the adapter said. */
  exitCode?: number | null;
  /**
   * The build that ran before there was a program to launch, when one did.
   *
   * Empty for every language whose generated file IS the program. Shown as a
   * terminal rather than summarised by a spinner: a build that fails says
   * why in its own output — MSBuild's errors, the missing package, the
   * syntax error on line 12 — and `Building…` throws all of that away and
   * replaces it with the one fact the person already knew.
   */
  buildOutput?: TranscriptEvent[];
  onSelectFrame: (id: number) => void;
  onStep: (how: Step) => void;
  /** Move the instruction pointer to the caret's line, where supported. */
  onJumpHere: () => void;
  /** Start a new session over the same file — the re-run after "finished". */
  onStart?: () => void;
  onStop: () => void;
  onRestart?: () => void;
  breakpointMute?: { muted: boolean; pending: boolean; toggle: () => void };
  onPause?: () => void;
  pausePending?: boolean;
  /** Ask the person for an expression to watch (the strip's "+ watch"). */
  onAddWatch: () => void;
  /** The adapter's exception filters that are switched on, by id. */
  exceptionFilters: string[];
  exceptionFiltersPending?: boolean;
  exceptionConditions?: import("./useDebugger").ExceptionConditions;
  exceptionFilterFailure?: string | null;
  onToggleExceptionFilter: (id: string) => void;
  onRemoveWatch: (expression: string) => void;
}

</storycode:copy>
<a id="f-09306f4ec1a5-STATUS_WORD"></a>
### `STATUS_WORD`

<storycode:copy id="f-09306f4ec1a5-STATUS_WORD">
const STATUS_WORD: Record<DebugStripProps["status"], string> = {
  idle: "",
  starting: "starting…",
  running: "running…",
  unconfirmed:"unconfirmed · stop observation unavailable",
  stopping:"stopping…",
  paused: "paused",
  finished: "finished",
  failed: "failed",
};

</storycode:copy>
<a id="f-09306f4ec1a5-statusWord"></a>
### `statusWord`

The status word, with the exit info a finished program earned. The session
behind it is already gone — reaped server-side the moment the program ended
— so this line and the local breakpoints are all that remains of it.

<storycode:copy id="f-09306f4ec1a5-statusWord">
/**
 * The status word, with the exit info a finished program earned. The session
 * behind it is already gone — reaped server-side the moment the program ended
 * — so this line and the local breakpoints are all that remains of it.
 */
export function statusWord(status: DebugStripProps["status"], exitCode?: number | null): string {
  if (status !== "finished") return STATUS_WORD[status];
  return exitCode === null || exitCode === undefined
    ? "finished"
    : `finished — exit code ${exitCode}`;
}

</storycode:copy>
<a id="f-09306f4ec1a5-DebugStrip"></a>
### `DebugStrip`

Evaluate submits an explicit expression in the paused frame. Suggestions
come from already reported locals and never send requests. Changing the pause,
thread or frame retires the popover’s evaluation result. The adapter can offer
its own replacements for an explicit Suggest request. Selecting one edits the
draft without evaluating it.

Thread inspection lives inside the existing floating Debug options menu. It adds no gutter slot or content-space reservation. The selector shows only the admitted current list, keeps the confirmed selection while a request is pending, and explicitly distinguishes an unavailable stop identity from an unread or failed provider capability.

The stepping buttons use a down arrow for movement within the current frame and a vertical bar for the call boundary. The arrows toward and away from that boundary distinguish entering a call from leaving it. The debugger’s reported stop still determines where the group appears.

Run to Cursor and Force Run to Cursor take the current authored line from the retained editor at activation. It reuses the guarded Run to Line command, including the saved source proof and current stop. The debugger's floating menu leaves the editor viewport and selection in place.

<storycode:copy id="f-09306f4ec1a5-DebugStrip">
function DebugValueRow({node,read,expand,collapse,edit,pending}:{edit?:DebugStripProps['editVariable'];pending?:boolean;node:import('./DebugValueTree').DebugValueNode;read?:DebugStripProps['valueNode'];expand?:DebugStripProps['expandValue'];collapse?:DebugStripProps['collapseValue']}){
 const [draft, setDraft] = useState<string | null>(null);
 return <div style={{marginLeft:node.depth?8:0}} data-debug-value-node={node.id}><code>{node.name} = {node.value.slice(0,4096)}{node.type?` · ${node.type}`:''}</code>{edit && node.writableContainer && (draft === null
   ? <button type="button" disabled={pending} onClick={() => setDraft(node.value)}>Edit {node.name}</button>
   : <span>
       <input aria-label={`New value for ${node.name}`} maxLength={16384} value={draft}
         onChange={event => setDraft(event.target.value)} />
       <button type="button" disabled={pending} onClick={() => edit(node.id, draft)}>Set value</button>
       <button type="button" onClick={() => setDraft(null)}>Cancel</button>
     </span>)}{node.value.length>4096&&<small> Value abbreviated; debugger detail reading retains the reported value.</small>}{node.reference>0&&<button type="button" aria-label={`${node.expanded?'Collapse':'Expand'} value ${node.name}`} disabled={!!node.pending||!(node.expanded?collapse:expand)} title={!!node.pending ? "A read of this value is already in progress." : !(node.expanded?collapse:expand) ? "Refresh the current debugger stop to inspect this value." : undefined} onClick={()=>node.expanded?collapse?.(node.id):expand?.(node.id)}>{node.expanded?'−':'+'}</button>}{node.pending&&<p role="status">Reading children…</p>}{node.error&&<><p role="status">{node.error}</p><button type="button" onClick={()=>expand?.(node.id)}>Retry children of {node.name}</button></>}{node.expanded&&node.children?.length===0&&<p>No children reported.</p>}{node.expanded&&node.children?.map(id=>{const child=read?.(id);return child?<DebugValueRow key={id} node={child} read={read} expand={node.pending?undefined:expand} collapse={collapse} edit={edit} pending={pending}/>:null;})}</div>;
}

function LoadedModules({ model }: { model: import("./useDebugger").ModuleControl }) {
  const [requestedPage, setPage] = useState(0);
  const inventory = model.inventory;
  const count = inventory?.modules.length ?? 0;
  const lastPage = Math.max(0, Math.ceil(count / 40) - 1);
  const page = Math.min(requestedPage, lastPage);
  return <section aria-label="Loaded modules">
    <button type="button" disabled={model.pending} onClick={model.read}>
      {model.pending ? "Reading modules…" : inventory ? "Refresh loaded modules" : "Read loaded modules"}
    </button>
    {model.failure && <p role="status">{model.failure}</p>}
    {inventory && <>
      <p>{inventory.snapshot ? "Adapter module snapshot" : "Observed module events"} · {count} modules
        {inventory.truncated && " · incomplete inventory"}</p>
      <ul>{inventory.modules.slice(page * 40, page * 40 + 40).map((row, index) => (
        <li key={page * 40 + index}>
          <strong>{row.name}</strong>{row.version && ` · ${row.version}`}
          {row.symbol_status && <div>{row.symbol_status}</div>}
          {row.path && <code>{row.path}</code>}
          {row.symbol_file && <div>Symbols <code>{row.symbol_file}</code></div>}
        </li>
      ))}</ul>
      {lastPage > 0 && <>
        <button type="button" disabled={page === 0} onClick={() => setPage(page - 1)}>Previous modules</button>
        <button type="button" disabled={page === lastPage} onClick={() => setPage(page + 1)}>Next modules</button>
      </>}
    </>}
  </section>;
}

export function breakpointReadingPage(groups:NonNullable<DebugStripProps['breakpointIntentions']>,requested:number) {
 const total=groups.reduce((count,group)=>count+group.marks.length,0),page=Math.max(0,Math.min(Number.isInteger(requested)?requested:0,Math.max(0,Math.ceil(total/64)-1)));let offset=0;const rows:string[]=[];
 for(const group of groups){const first=Math.max(0,page*64-offset),last=Math.min(group.marks.length,(page+1)*64-offset);for(let index=first;index<last;index++){const mark=group.marks[index];rows.push(`${group.historical?'Earlier':'Retained'} source ${group.source} · ${group.hash?.slice(0,8)??'hash unconfirmed'} · ${group.namespace??'namespace unconfirmed'}\n  line ${mark.line+1}${mark.enabled===false?" · disabled":""}${mark.condition?` if ${mark.condition}`:''}${mark.hit_condition?` hit ${mark.hit_condition}`:''}${mark.log_message?` log ${mark.log_message}`:''}`);}offset+=group.marks.length;if(offset>=(page+1)*64)break;}
 return {total,page,rows};
}
function EvaluateExpression({ query, variables, complete }: {
  query: NonNullable<DebugStripProps["query"]>;
  variables: readonly Variable[];
  complete?: DebugStripProps["completeExpression"];
}) {
  const suggestions = useId();
  const field = useRef<HTMLInputElement>(null);
  const draftRevision = useRef(0);
  const [options, setOptions] = useState<import("./client").ExpressionCompletion[] | null>(null);
  const [suggesting, setSuggesting] = useState(false);
  const [suggestionFailure, setSuggestionFailure] = useState(false);
  const [expression, setExpression] = useState("");
  const [pending, setPending] = useState(false);
  const [reading, setReading] = useState<{ expression: string; value: string | null } | null>(null);
  const names = [...new Set(variables.map(variable => variable.name).filter(Boolean))].slice(0, 100);

  async function requestSuggestions() {
    if (!complete || !field.current || suggesting) return;
    const seen = draftRevision.current;
    const cursor = field.current.selectionStart ?? expression.length;
    setSuggesting(true);
    setOptions(null);
    setSuggestionFailure(false);
    const result = await complete(expression, cursor).catch(() => null);
    setSuggesting(false);
    if (seen !== draftRevision.current || !field.current || field.current.selectionStart !== cursor) return;
    setOptions(result);
    setSuggestionFailure(result === null);
  }

  function accept(option: import("./client").ExpressionCompletion) {
    const end = option.start + option.length;
    const selected = option.start + option.selection_start;
    const selectionEnd = selected + option.selection_length;
    if (end > expression.length || selectionEnd > option.start + option.text.length) return;
    setExpression(expression.slice(0, option.start) + option.text + expression.slice(end));
    setOptions(null);
    draftRevision.current++;
    requestAnimationFrame(() => {
      field.current?.focus();
      field.current?.setSelectionRange(selected, selectionEnd);
    });
  }

  async function evaluate() {
    const text = expression.trim();
    if (!text || pending) return;
    setPending(true);
    setOptions(null);
    setReading(null);
    try {
      setReading({ expression: text, value: await query(text) });
    } catch {
      setReading({ expression: text, value: null });
    } finally {
      setPending(false);
    }
  }

  return <details>
    <summary>Evaluate expression</summary>
    <form onSubmit={event => { event.preventDefault(); void evaluate(); }}>
      <label>Expression <input ref={field} value={expression} onChange={event => {
        draftRevision.current++;
        setExpression(event.target.value);
        setOptions(null);
        setSuggestionFailure(false);
      }} list={names.length ? suggestions : undefined} disabled={pending} maxLength={4096} /></label>
      {names.length > 0 && <datalist id={suggestions}>
        {names.map(name => <option key={name} value={name} />)}
      </datalist>}
      <button type="submit" disabled={pending || !expression.trim()}>
        {pending ? "Evaluating…" : "Evaluate"}
      </button>
      {complete && <button type="button" disabled={pending || suggesting} onClick={() => void requestSuggestions()}>
        {suggesting ? "Reading suggestions…" : "Suggest"}
      </button>}
    </form>
    {options?.length === 0 && <p role="status">No adapter suggestions.</p>}
    {suggestionFailure && <p role="status">Adapter suggestions unavailable.</p>}
    {!!options?.length && <ul aria-label="Expression suggestions">
      {options.map((option, index) => <li key={index}><button type="button" onClick={() => accept(option)}>
        {option.label}
      </button></li>)}
    </ul>}
    {reading && <p role="status" aria-label="Evaluation result"><code>{reading.expression}</code>{" · "}
      {reading.value === null ? "No value returned." : <code>{reading.value}</code>}
    </p>}
  </details>;
}

export function DebugStrip(props: DebugStripProps) {
  const attemptedInstallations = useRef(new Set<string>());
  useEffect(() => {
    if (["idle", "paused", "running", "finished"].includes(props.status)) attemptedInstallations.current.clear();
  }, [props.status]);
  const [targetLine,setTargetLine]=useState("1");
  const [functionName, setFunctionName] = useState("");
  const [expressionTarget, setExpressionTarget] = useState("");
  const [expressionValue, setExpressionValue] = useState("");
  const [functionCondition, setFunctionCondition] = useState("");
  const [functionHitCondition, setFunctionHitCondition] = useState("");
  const name = functionName.trim();
  const condition = props.capabilities?.conditional_breakpoints ? functionCondition.trim() : "";
  const hitCondition = props.capabilities?.hit_conditional_breakpoints ? functionHitCondition.trim() : "";
  const functionEntry: FunctionBreakpoint = condition || hitCondition
    ? { name, ...(condition ? { condition } : {}), ...(hitCondition ? { hit_condition: hitCondition } : {}) }
    : name;
  const editingFunction = props.functionBreakpoints?.names.some(entry => functionBreakpointName(entry) === name);
  const saveFunctionBreakpoint = () => {
    const control = props.functionBreakpoints;
    if (!control || !name) return;
    control.replace(editingFunction
      ? control.names.map(entry => functionBreakpointName(entry) === name ? functionEntry : entry)
      : [...control.names, functionEntry]);
    setFunctionName("");
    setFunctionCondition("");
    setFunctionHitCondition("");
  };
  const [breakpointPage,setBreakpointPage]=useState(0),retained=breakpointReadingPage(props.breakpointIntentions??[],breakpointPage);
  const testChoice=props.sourceTestIntent?.choice??props.sourceTest?.choice;
  const paused = props.status === "paused",selectedSourceFrame=props.frames.find(frame=>frame.id===props.selectedFrame);
  // A terminal state: the session no longer exists, and the strip's job is
  // to say how it ended and offer the way back in.
  const over = props.status === "finished" || props.status === "failed" || props.status === "idle"&&!!testChoice;
  const back = backwardsControl(props.capabilities);
  const { onStep, status } = props;
  const positionalBlock = props.threadSelecting ? "Wait for the thread selection to finish."
    : !props.positionSourceBound ? "The debugger stop no longer matches the saved source."
    : !selectedSourceFrame?.in_document ? "Select a stack frame in this document." : undefined;
  const numericLine = Number(targetLine);
  const lineBlock = positionalBlock ?? (!Number.isSafeInteger(numericLine) || numericLine < 1
    ? "Enter a positive whole line number." : undefined);
  const runBlock = !props.onRunTo ? "Running to a line is unavailable in this session." : undefined;
  const cursorBlock = runBlock ?? positionalBlock ?? (!props.editorView ? "Open the source editor and place the cursor." : undefined);
  const runToCursor = (force = false) => {
    const view = props.editorView;
    if (!view?.dom.isConnected || cursorBlock) return;
    const line = view.state.doc.lineAt(view.state.selection.main.head);
    if (force) props.onRunTo?.(line.number - 1, true);
    else props.onRunTo?.(line.number - 1);
  };

  // The keys the tooltips promise. Bound only while a step can act, so the
  // browser keeps its own F5 the rest of the time.
  useEffect(() => {
    if (!["paused", "running", "starting","unconfirmed","stopping"].includes(status)) return;
    const onKey = (event: KeyboardEvent) => {
      if (event.defaultPrevented || (props.editorView && !debugViewFocused(props.editorView))) return;
      if (isAction(event, "debug.stop")) { event.preventDefault(); props.onStop(); return; }
      if (!debugKeysActive(status)||props.threadSelecting) return;
      const how = isAction(event, "debug.continue") ? "continue"
        : isAction(event, "debug.over") ? "over" : isAction(event, "debug.in") ? "in" : isAction(event, "debug.out") ? "out" : null;
      if (!how) return;
      event.preventDefault();
      onStep(how);
    };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, [status, onStep, props.editorView, props.onStop,props.threadSelecting]);

  // Idle means no session and nothing to say: the script's gutter icon is the
  // way in, and chrome for a debugger nobody started is noise.
  if (props.status === "idle"&&!testChoice) return null;

  // Shown while the build is the thing happening, and kept when the start
  // failed — which is the case it exists for. Once the program is running,
  // a successful build's log is a wall of text between a person and the
  // frame they are looking at.
  const build = props.buildOutput ?? [];
  const showBuild =
    build.length > 0 && (props.status === "starting" || props.status === "failed");

  const controls = (
    <div className="debug-strip" role="toolbar" aria-label="Debugger">
      <span className={`debug-strip__dot debug-strip__dot--${props.status}`} aria-hidden="true" />
      <span className="debug-strip__status" role="status" data-tip={props.launchTarget ? `Launch target: ${props.launchTarget}` : undefined}>
        {props.program ? `${props.program} · ` : ""}
        {props.offerInstall ? "Debugger setup" : statusWord(props.status, props.exitCode)}
      </span>
      {/* The way back in, once the session is over: the server reaped it
          with the program, so the only meaningful verb left is a fresh
          start — with the breakpoints kept locally for exactly this. */}
      {over && !props.offerInstall && !testChoice && props.onStart && (
        <IconButton
          glyph="▶"
          label="Debug again"
          hint="Start a new session over the same file. Your breakpoints are kept."
          onClick={props.onStart}
        />
      )}
      {/* The stepping verbs, only while there is a program to step: after
          the end there is nothing they could act on, and a row of disabled
          buttons next to "finished" reads as a session that still exists. */}
      {props.onRestart && (status === "running" || paused) && (
        <IconButton glyph="↻" label="Restart debugger"
          hint="Stop and relaunch the selected program with its breakpoints"
          onClick={props.onRestart} />
      )}
      {props.breakpointMute && (
        <IconButton glyph={props.breakpointMute.muted ? "○" : "●"}
          label={props.breakpointMute.muted ? "Unmute breakpoints" : "Mute breakpoints"}
          hint="Temporarily suspend or restore all enabled breakpoints for this session"
          disabled={props.breakpointMute.pending} onClick={props.breakpointMute.toggle} />
      )}
      {status === "running" && props.onPause && (
        <IconButton glyph="Ⅱ" label={props.pausePending ? "Pausing" : "Pause"}
          hint="Pause the running program to inspect its stack"
          disabled={props.pausePending} onClick={props.onPause} />
      )}
      {!over && paused && (
        <IconButton
          glyph="▶"
          label="Continue"
          hint={`Run until the next breakpoint (${formatBinding(bindingOf("debug.continue"))})`}
          disabled={!paused||props.threadSelecting}
          onClick={() => props.onStep("continue")}
        />
      )}
      {!over && paused && (
        <IconButton
          glyph="↓"
          label="Step over"
          hint={`Advance without stepping into calls (${formatBinding(bindingOf("debug.over"))})`}
          disabled={!paused||props.threadSelecting}
          onClick={() => props.onStep("over")}
        />
      )}
      {!over && paused && (
        <IconButton
          glyph="⇥"
          label="Step into"
          hint={`Stop inside this call (${formatBinding(bindingOf("debug.in"))})`}
          disabled={!paused||props.threadSelecting}
          onClick={() => props.onStep("in")}
        />
      )}
      {!over && paused && (
        <IconButton
          glyph="↤"
          label="Step out"
          hint={`Stop where this function returns (${formatBinding(bindingOf("debug.out"))})`}
          disabled={!paused||props.threadSelecting}
          onClick={() => props.onStep("out")}
        />
      )}
      {/* The backwards control, whichever one this adapter has. Where it has
          neither, nothing is shown rather than something disabled with no
          explanation. */}
      {!over && paused && back && (
        <IconButton
          glyph={back.kind === "step_back" ? "◀" : back.kind === "drop_frame" ? "↺" : "⤒"}
          label={back.label}
          hint={back.hint}
          disabled={!paused||props.threadSelecting}
          onClick={() => {
            // `jump` needs a target line and is not a step; the other two are
            // the server's own verbs.
            if (back.kind === "jump") props.onJumpHere();
            else props.onStep(back.kind === "step_back" ? "back" : "drop_frame");
          }}
        />
      )}
      {/* While a session lives, this ends it; once it is over there is
          nothing left to end — the server reaped it — so the same slot
          clears the strip instead. */}
      <IconButton
        glyph={over ? "✕" : "■"}
        label={over ? "Dismiss" : "Stop"}
        hint={
          over
            ? "Clear this. The session is already over and its scratch copy is deleted."
            : "End the session. The scratch copy it ran in is deleted with it."
        }
        className="debug-strip__stop"
        onClick={over&&testChoice?props.releaseSourceTest??props.onStop:props.onStop}
      />
      {props.locationActions}
      {/* The stack, as a combo box: pick a frame, and the gutter marks, the
          paused line and the inline values follow it. */}
      <MoreActions glyph="⚙" label="Debug options" retainOnAction onOpenChange={open=>{if(!open)props.closeValues?.();}}>
      <span>{props.launchTarget ?? props.program ?? ""} · {statusWord(props.status, props.exitCode)}</span>
      {testChoice&&<section aria-label="Test debug process"><strong>{testChoice.candidateName} · {testChoice.selection.kind}</strong><p>Process-only debugger state: {props.sourceTest?.phase??props.status}. Collected test verdicts are unavailable.</p>{!['starting','running','paused','unconfirmed','stopping'].includes(props.status)&&<button type="button" onClick={props.releaseSourceTest}>Release retained test selection</button>}<p>Use Source tests to prepare a fresh Debug choice. This session does not restart as an ordinary program.</p></section>}
      {!over && <>
      {props.modules && <LoadedModules model={props.modules} />}
      {paused && props.query && props.selectedFrame !== null && !props.threadSelecting && (
        <EvaluateExpression key={JSON.stringify([props.threadStop, props.selectedThread, props.selectedFrame])}
          query={props.query} complete={props.completeExpression} variables={props.frameVariablesPending ? [] : props.variables ?? []} />
      )}
      {paused && props.setExpression && props.selectedFrame !== null && (
        <details>
          <summary>Set expression value</summary>
          <label>Target expression <input value={expressionTarget} maxLength={4096}
            onChange={event => setExpressionTarget(event.target.value)} /></label>
          <label>New value <input value={expressionValue} maxLength={16384}
            onChange={event => setExpressionValue(event.target.value)} /></label>
          <button type="button" disabled={props.threadSelecting || props.variableEditPending || !expressionTarget.trim()}
            onClick={() => props.setExpression?.(expressionTarget, expressionValue)}>Set expression value</button>
        </details>
      )}
      {paused && props.disassembly && (
        <section aria-label="Disassembly">
          <button type="button" disabled={props.threadSelecting || props.disassembly.pending}
            onClick={props.disassembly.read}>{props.disassembly.pending ? "Reading instructions…" : "Read disassembly"}</button>
          {props.disassembly.failure && <p role="status">{props.disassembly.failure}</p>}
          {props.disassembly.instructions && (
            props.disassembly.instructions.length === 0 ? <p>No instructions reported.</p> :
              <pre tabIndex={0} aria-label="Instructions" style={{ maxHeight: "min(16rem, 40vh)", overflow: "auto" }}>
                {props.disassembly.instructions.map(row =>
                [row.address, row.bytes, row.symbol, row.instruction].filter(Boolean).join("  ")).join("\n")}</pre>
          )}
        </section>
      )}
      {paused && props.exceptionInfo && (
        <section aria-label="Exception details">
          <button type="button" disabled={props.threadSelecting || props.exceptionInfo.pending}
            onClick={props.exceptionInfo.read}>{props.exceptionInfo.pending ? "Reading exception…" : "Read exception details"}</button>
          {props.exceptionInfo.failure && <p role="status">{props.exceptionInfo.failure}</p>}
          {props.exceptionInfo.details && (
            <>
              <strong>{props.exceptionInfo.details.type_name ?? props.exceptionInfo.details.id}</strong>
              <p>{props.exceptionInfo.details.message ?? props.exceptionInfo.details.description}</p>
              <p>Break mode {props.exceptionInfo.details.break_mode}</p>
              {props.exceptionInfo.details.stack_trace && <pre>{props.exceptionInfo.details.stack_trace}</pre>}
            </>
          )}
        </section>
      )}
      {props.functionBreakpoints && (
        <section aria-label="Function breakpoints">
          <label>Function name <input value={functionName} maxLength={512}
            onChange={event => setFunctionName(event.target.value)} /></label>
          {props.capabilities?.conditional_breakpoints && (
            <label>Condition <input value={functionCondition} maxLength={4096}
              onChange={event => setFunctionCondition(event.target.value)} /></label>
          )}
          {props.capabilities?.hit_conditional_breakpoints && (
            <label>Hit condition <input value={functionHitCondition} maxLength={4096}
              onChange={event => setFunctionHitCondition(event.target.value)} /></label>
          )}
          <button type="button" disabled={props.functionBreakpoints.pending || !name ||
            (!editingFunction && props.functionBreakpoints.names.length >= 128)}
            onClick={saveFunctionBreakpoint}>{editingFunction ? "Update function breakpoint" : "Add function breakpoint"}</button>
          {props.functionBreakpoints.names.map(entry => {
            const name = functionBreakpointName(entry);
            const condition = typeof entry === "string" ? undefined : entry.condition;
            const hit = typeof entry === "string" ? undefined : entry.hit_condition;
            return <div key={name}>
              <code>{name}{condition && ` if ${condition}`}{hit && ` hit ${hit}`}</code>{" "}
              <button type="button" aria-label={`Edit function breakpoint ${name}`}
                disabled={props.functionBreakpoints?.pending}
                onClick={() => { setFunctionName(name); setFunctionCondition(condition ?? ""); setFunctionHitCondition(hit ?? ""); }}>Edit</button>
              <button type="button" aria-label={`Remove function breakpoint ${name}`}
                disabled={props.functionBreakpoints?.pending}
                onClick={() => props.functionBreakpoints?.replace(props.functionBreakpoints.names.filter(item => functionBreakpointName(item) !== name))}>Remove</button>
            </div>;
          })}
        </section>
      )}
      {paused && props.smartStep && (
        <section aria-label="Smart Step Into">
          <button type="button" disabled={props.threadSelecting || props.smartStep.pending}
            onClick={props.smartStep.read}>{props.smartStep.pending ? "Reading calls…" : "Smart Step Into"}</button>
          {props.smartStep.targets?.length === 0 && <p>No calls reported for this frame.</p>}
          {props.smartStep.targets?.map(target => (
            <button type="button" key={target.id} disabled={props.threadSelecting}
              onClick={() => props.smartStep?.choose(target.id)}>{target.label}</button>
          ))}
        </section>
      )}
      {paused && props.capabilities?.force_step_over && (
        <button type="button" disabled={props.threadSelecting} onClick={() => props.onStep("force_over")}>Force step over</button>
      )}
      {paused&&props.capabilities?.source_content===true&&(selectedSourceFrame?.source_reference??0)>0&&props.readAdapterSource&&<button onClick={()=>props.readAdapterSource?.(props.selectedFrame??undefined)}>Read adapter source</button>}
      {props.adapterSource&&<AdapterSourcePanel model={props.adapterSource}/>}
      {paused&&props.frames.length>0&&<p>{(selectedSourceFrame?.source_reference??0)>0?"The adapter owns this frame source; workspace text is not its source bytes.":selectedSourceFrame?.source_hash?"Source identities come from captured mappings and are checked before navigation; they do not prove the executed runtime revision.":"Frame source identity is unbound; locations open readable text without a precise source position."}</p>}
      {paused&&props.readThreads&&<section aria-label="Debugger threads"><button type="button" disabled={props.threadStop==null||props.threadSelecting} title={props.threadStop==null ? "Pause the debugger at a current stop first." : props.threadSelecting ? "Wait for the thread selection to finish." : undefined} onClick={props.readThreads}>{props.threadPending?'Refresh thread request':'Read threads'}</button>
        <p role="status">{props.threadMessage??(props.threadPending?'Reading adapter threads…':props.threadStop==null?'Current stop identity unavailable; thread selection is not supported by this connection.':props.threads?.length?'Adapter-reported threads at this pause. A reported thread may still be running.':'No thread list requested at this pause.')}</p>
        {!!props.threads?.length&&<label>Thread <select aria-label="Debugger thread" value={props.selectedThread??''} disabled={props.threadPending||!props.selectThread} title={props.threadPending ? "A thread request is in progress." : !props.selectThread ? "The current adapter has no thread selector." : undefined} onChange={event=>props.selectThread?.(Number(event.target.value))}>{props.threads.map(thread=><option key={thread.id} value={thread.id}>{thread.name} · {thread.id}</option>)}</select></label>}
      </section>}
      {props.status==='unconfirmed'&&<button type="button" onClick={props.refreshState} disabled={!props.refreshState} title={!props.refreshState ? "The current session cannot refresh its stop." : undefined}>Read current stop</button>}
      {props.breakpointNotice&&<p role="status">{props.breakpointNotice}</p>}
      {retained.total>0&&<details><summary>Retained breakpoint intentions</summary><p>Readonly source wishes; they never authorize coordinates in changed source. Earlier history retains the latest 32 snapshot groups in memory.</p>{retained.total>64&&<div><button type="button" disabled={retained.page===0} title={retained.page===0 ? "You’re on the first page." : undefined} onClick={()=>setBreakpointPage(retained.page-1)}>Previous breakpoint intentions</button><span>{retained.page+1} / {Math.ceil(retained.total/64)}</span><button type="button" disabled={(retained.page+1)*64>=retained.total} title={(retained.page+1)*64>=retained.total ? "You’re on the last page." : undefined} onClick={()=>setBreakpointPage(retained.page+1)}>Next breakpoint intentions</button></div>}<pre aria-label="Retained breakpoint reading">{retained.rows.join('\n')}</pre></details>}
      {paused && (props.capabilities?.run_to || props.capabilities?.goto_targets) && (
        <section aria-label="Positional debugger movement">
          {props.capabilities?.run_to && (
            <button type="button" disabled={!!cursorBlock} title={cursorBlock} onClick={() => runToCursor()}>Run to cursor</button>
          )}
          {props.capabilities?.force_run_to && (
            <button type="button" disabled={!!cursorBlock} title={cursorBlock}
              onClick={() => runToCursor(true)}>Force run to cursor</button>
          )}
          <label>Target line <input aria-label="Debugger target line" type="number" min="1"
            value={targetLine} onChange={event => setTargetLine(event.target.value)} /></label>
          {props.capabilities?.run_to && (
            <button type="button" disabled={!!(runBlock ?? lineBlock)} title={runBlock ?? lineBlock}
              onClick={() => props.onRunTo?.(numericLine - 1)}>Run to line</button>
          )}
          {props.capabilities?.goto_targets && (
            <button type="button" disabled={!props.onJumpTo || !!lineBlock}
              title={!props.onJumpTo ? "Moving the instruction pointer is unavailable in this session." : lineBlock}
              onClick={() => props.onJumpTo?.(numericLine - 1)}>Move instruction pointer to line</button>
          )}
        </section>
      )}
      {!!props.launchNotices?.length&&<section aria-label="Launch source notices"><strong>Source inventory notices</strong>{props.launchNotices.map((notice,index)=><p key={index} role="status">{notice}</p>)}</section>}
      {props.stackMessage&&<p role="status">Stack read unavailable: {props.stackMessage}</p>}{props.frameVariablesMessage&&<p role="status">Frame locals unavailable: {props.frameVariablesMessage}</p>}{props.frameVariablesPending&&<p role="status">Reading selected-frame locals…</p>}
      {(!paused||!!props.stackMessage)&&!!props.historicalFrames?.length&&<details><summary>Previous reported stack · historical, not navigable</summary><pre>{props.historicalFrames.map(frameLabel).join("\n")}</pre></details>}
      {props.frames.length > 0 && (
        <select
          className="debug-strip__stack"
          disabled={!paused||props.threadSelecting} title={!paused ? "Pause the debugger first." : props.threadSelecting ? "Wait for the thread selection to finish." : undefined}
          aria-label="Call stack"
          value={props.selectedFrame ?? ""}
          onChange={(event) => props.onSelectFrame(Number(event.target.value))}
        >
          {props.frames.map((frame) => (
            <option key={frame.id} value={frame.id}>
              {frameLabel(frame)}
            </option>
          ))}
        </select>
      )}
      {paused&&!props.threadSelecting&&!props.stackMessage&&!props.frameVariablesPending&&!props.frameVariablesMessage&&props.variableRoots===undefined&&props.variables!==undefined&&(props.selectedFrame===props.frames[0]?.id||props.capabilities?.frame_locals)&&<section aria-label="Selected-frame locals"><strong>Selected-frame locals</strong>{props.variables.length?<pre>{props.variables.slice(0,512).map(variable=>{const type=variable.type_name??variable.type;return `${variable.name} = ${variable.value}${type?` · ${type}`:''}`;}).join('\n')}</pre>:<p>No variables reported for this frame.</p>}{props.variables.length>512&&<p>Showing the first 512 of {props.variables.length} reported variables.</p>}</section>}
      {props.valueNotice&&<p role="status">{props.valueNotice}</p>}
      {paused&&!props.threadSelecting&&props.variableRoots!==undefined&&<section aria-label="Selected-frame values">{props.variableRoots.length?props.variableRoots.map(node=><DebugValueRow key={node.id} node={node} read={props.valueNode} expand={props.expandValue} collapse={props.collapseValue} edit={props.editVariable} pending={props.variableEditPending}/>):<p>{props.frameVariablesPending?'Reading selected-frame locals…':props.frameVariablesMessage?'Selected-frame values unavailable.':'No values reported for this frame.'}</p>}</section>}
      {!!props.valueHistory?.length&&<details><summary>Previous values · historical</summary><pre>{props.valueHistory.join('\n')}</pre></details>}
      {paused&&props.frames.length>0&&props.selectedFrame!==props.frames[0]?.id&&!props.capabilities?.frame_locals&&<p>Local variables are not reported for this frame; use an explicit watch or expression.</p>}
      {/* The adapter's OWN exception filters. Never a list written here:
          Python offers "raised" and "uncaught", a JVM offers caught and
          uncaught, and an adapter with none draws nothing. */}
      {(props.capabilities?.exception_filters ?? []).map((filter) => {
        const on = props.exceptionFilters.includes(filter.id);
        const conditions = props.exceptionConditions;
        const activeCondition = conditions?.options.find(option => option.filter_id === filter.id)?.condition;
        const disabled = props.exceptionFiltersPending || (props.status !== "paused" && props.status !== "running");
        return (
          <div key={filter.id}>
          <button
            type="button"
            role="switch"
            aria-checked={on}
            disabled={disabled || activeCondition !== undefined}
            className={`debug-strip__exception${on ? " on" : ""}`}
            data-tip={`Stop when an exception is ${filter.label.toLowerCase()}`}
            onClick={() => props.onToggleExceptionFilter(filter.id)}
          >
            {filter.label}
          </button>
          {conditions && <details>
            <summary>{activeCondition ? "Active exception condition" : "Add exception condition"}</summary>
            <form onSubmit={event => {
              event.preventDefault();
              const condition = new FormData(event.currentTarget).get("condition");
              if (typeof condition === "string" && condition.trim()) conditions.set(filter.id, condition);
            }}>
              <label>{filter.label} condition <input name="condition" key={activeCondition ?? ""}
                defaultValue={activeCondition ?? ""} maxLength={4096} required disabled={disabled} /></label>
              <button type="submit" disabled={disabled}>Apply condition</button>
              {activeCondition && <button type="button" disabled={disabled}
                onClick={() => conditions.set(filter.id, "")}>Remove condition</button>}
            </form>
          </details>}
          </div>
        );
      })}
      {props.exceptionFilterFailure && <p role="status">{props.exceptionFilterFailure}</p>}
      <button
        type="button"
        className="debug-strip__watch-add"
        onClick={props.onAddWatch}
        data-tip="Watch an expression — its value appears at the end of the line that mentions it"
      >
        + watch
      </button>
      {/* The watched expressions, each removable here. Their VALUES live in
          the editor, faded at the end of the lines that mention them. */}
      {props.watches.map((watch) => (
        <span key={watch.expression} className="debug-strip__watch mono">
          {watch.expression} <span> · last reported </span><output aria-label={`Value of watch ${watch.expression}`} style={{whiteSpace:"pre-wrap",overflowWrap:"anywhere"}}>{watch.value??"No value reported at this stop"}</output>
          <button
            type="button"
            aria-label={`Stop watching ${watch.expression}`}
            data-tip={`Stop watching ${watch.expression}`}
            onClick={() => props.onRemoveWatch(watch.expression)}
          >
            ×
          </button>
        </span>
      ))}
      </>}
      </MoreActions>
      {/* The failure, in the one place a session's chrome is. Its own element
          rather than appended to the status word, which read as one unbroken
          sentence of two different weights.

          When the failure is a missing tool this machine can fetch, the
          button IS the message: printing "install one with `hick dap install
          python`" next to a control that does exactly that is telling
          somebody to go and do by hand what is in front of them. */}
      {props.message && !props.offerInstall && (
        <span className="debug-strip__error" role="alert" data-tip={props.message}>
          {props.message}
        </span>
      )}
      {props.offerInstall && !testChoice && props.onStart && (
        <MissingTool
          offer={props.offerInstall}
          detail={props.message}
          onInstall={props.onInstall}
          onReady={props.onStart}
          attempted={attemptedInstallations.current}
          sourceIdentity={() => JSON.stringify([props.program, props.launchTarget, props.reading?.source.revision, props.reading?.scope, setupEditorId(props.editorView), props.editorView?.state.doc.toString()])}
        />
      )}
    </div>
  );
  return <>
    {props.reading && <ObservationReading reading={props.reading} changed={props.readingChanged} historical={props.status !== "paused" || props.selectedFrame !== props.reading.scope.frame || props.observationScope!==undefined&&(!props.observationScope||(["session","run","stop","frame","invocation"] as const).some(key=>props.observationScope![key]!==props.reading!.scope[key]))} />}
    {props.editorView ? <DebugGutterControls view={props.editorView} line={props.pausedLine} program={props.program} active={!over}>{controls}</DebugGutterControls> : <PaneHeaderContent part="actions">{controls}</PaneHeaderContent>}
    {showBuild && (
      <div className="debug-build" data-testid="debug-build">
        <div className="debug-build__title">
          the build, as it ran — this is not a transcript and nothing is
          verified against it
        </div>
        <WatchingTerminal events={build} live={props.status === "starting"} />
      </div>
    )}
    </>;
}
</storycode:copy>

### Assemble `apps/web/src/debug/DebugStrip.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/debug/DebugStrip.tsx"><storycode:paste select="#f-09306f4ec1a5-frameLabel"/><storycode:paste select="#f-09306f4ec1a5-stepForKey"/><storycode:paste select="#f-09306f4ec1a5-debugKeysActive"/><storycode:paste select="#f-09306f4ec1a5-installations"/><storycode:paste select="#f-09306f4ec1a5-setupEditors"/><storycode:paste select="#f-09306f4ec1a5-setupEditorId"/><storycode:paste select="#f-09306f4ec1a5-MissingTool"/><storycode:paste select="#f-09306f4ec1a5-IconButton"/><storycode:paste select="#f-09306f4ec1a5-DebugStripProps"/><storycode:paste select="#f-09306f4ec1a5-STATUS_WORD"/><storycode:paste select="#f-09306f4ec1a5-statusWord"/><storycode:paste select="#f-09306f4ec1a5-DebugStrip"/></storycode:file>


## Exercise this mechanism

The test module below imports this implementation directly. Keep the assertions with the mechanism they exercise; passing reconstruction alone does not show those assertions ran.

<a id="output-1063c352c210"></a>
## `apps/web/src/debug/DebugStrip.test.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Explicit UI action dispatch checks scope, state, policy and retries](../../../../../guarantees/agent/ui-action-dispatch/contract.md), [Launch the artifact built from the selected compiled project](../../../../../guarantees/debugging/a-compiled-language-launches-what-a-build-produced/contract.md), [Install a supported missing debugger and resume the requested launch](../../../../../guarantees/debugging/a-missing-debugger-is-a-button/contract.md), [A Plain File Has The Same Debugger A Document Has](../../../../../guarantees/debugging/a-plain-file-has-the-same-debugger/contract.md), [An Exception Breakpoint Uses The Adapter's Own Filters](../../../../../guarantees/debugging/an-exception-breakpoint-uses-the-adapters-own-filters/contract.md), [Choose a launch without replacing the editor being read](../../../../../guarantees/debugging/debug-controls-preserve-editor-space/contract.md), [Every Shortcut Is A Setting](../../../../../guarantees/editor-intelligence/every-shortcut-is-a-setting/contract.md).

<a id="f-1063c352c210-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-1063c352c210-expression_statement">
import { UiActions } from "../lib/uiActions";
import { UiActionContext } from "../lib/uiActionBridge";
import { isAction } from "../lib/keymap";
import { act, cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import { afterEach, describe, expect, it, vi } from "vitest";
import { DebugStrip, debugKeysActive, frameLabel, stepForKey } from "./DebugStrip";
import type { DebugStripProps } from "./DebugStrip";
import type { TranscriptEvent } from "../api/types";

describe("the combo box's line for a frame", () => {
  it("names the function and the line it will return to", () => {
    expect(
      frameLabel({ id: 2, name: "line_total", line: 14, source: "orders.py", in_document: true }),
    ).toBe("line_total — line 15");
  });

  it("says external for a frame outside the document", () => {
    // A library frame has no line HERE, and inventing one would point at
    // whatever prose happens to share the number.
    expect(
      frameLabel({ id: 9, name: "json.loads", line: null, source: "json/__init__.py", in_document: false }),
    ).toBe("json.loads — external");
    expect(
      frameLabel({ id: 3, name: "runner", line: null, source: "orders.py", in_document: true }),
    ).toBe("runner — external");
  });

  it("names a frame in another file of the folder by that file and line", () => {
    // Protects docs/guarantees/debugging/a-plain-file-has-the-same-debugger.md
    // The callee in `tools/helpers.py` is not external: the app can open it,
    // and the stack should say where it is rather than shrug.
    expect(
      frameLabel({ id: 4, name: "double", line: null, source: "tools/helpers.py", source_line: 1, in_document: false }),
    ).toBe("double — tools/helpers.py:2");
    expect(
      frameLabel({ id: 5, name: "loads", line: null, source: "/usr/lib/python3/json/__init__.py", source_line: 3, in_document: false }),
    ).toBe("loads — external");
  });
});

</storycode:copy>
<a id="f-1063c352c210-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-1063c352c210-expression_statement-2">
describe("the function keys the tooltips promise", () => {
  it("maps F5, F10 and F11 to the steps their tooltips name", () => {
    // Continue is the keymap's (`debug.continue`), not this table's.
    expect(stepForKey("F5", false)).toBeNull();
    expect(isAction({ key: "F5", ctrlKey: false, metaKey: false, altKey: false, shiftKey: false }, "debug.continue")).toBe(true);
    expect(stepForKey("F10", false)).toBe("over");
    expect(stepForKey("F11", false)).toBe("in");
    expect(stepForKey("F11", true)).toBe("out");
  });

  it("claims no other key", () => {
    // Shift-F5 and Shift-F10 belong to the browser (reload, context menu);
    // taking them would be taking keys the tooltips never promised.
    expect(stepForKey("F5", true)).toBeNull();
    expect(stepForKey("F10", true)).toBeNull();
    expect(stepForKey("F12", false)).toBeNull();
    expect(stepForKey("Enter", false)).toBeNull();
  });

  it("acts only while paused", () => {
    // The guard that keeps F5 as the browser's reload the rest of the time.
    expect(debugKeysActive("paused")).toBe(true);
    for (const status of ["idle", "starting", "running", "finished", "failed"] as const) {
      expect(debugKeysActive(status)).toBe(false);
    }
  });
});

</storycode:copy>
<a id="f-1063c352c210-base"></a>
### `base`

Shared by every strip test, including the ones below this file's first
describe — it was scoped inside that one and the next block could not see it.

<storycode:copy id="f-1063c352c210-base">
// Shared by every strip test, including the ones below this file's first
// describe — it was scoped inside that one and the next block could not see it.
const base = (over: Partial<DebugStripProps> = {}): DebugStripProps => ({
  status: "paused",
  program: "orders.py",
  message: null,
  capabilities: null,
  exceptionFilters: [],
  onToggleExceptionFilter: () => {},
  frames: [
    { id: 2, name: "line_total", line: 14, source: "orders.py", in_document: true },
    { id: 3, name: "<module>", line: 20, source: "orders.py", in_document: true },
  ],
  selectedFrame: 2,
  watches: [],
  onSelectFrame: () => {},
  onStep: () => {},
  onJumpHere: () => {},
  onStart: () => {},
  onStop: () => {},
  onAddWatch: () => {},
  onRemoveWatch: () => {},
  ...over,
});

</storycode:copy>
<a id="f-1063c352c210-expression_statement-3"></a>
### `expression_statement`

<storycode:copy id="f-1063c352c210-expression_statement-3">
describe("the strip on the debugged block", () => {
  // Without cleanup, a strip from an earlier test keeps its key listener and
  // preventDefaults the F10 the next test fires.
  afterEach(cleanup);


  it("shows the build in a terminal while starting, and keeps it when the start failed", () => {
    // The spinner is the wrong answer: a build that fails says why in its
    // own output, and a `Building…` label throws that away.
    const built: TranscriptEvent[] = [
      { t: 0, kind: "cmd", data: "dotnet build --nologo --configuration Debug (app/app.csproj)" },
      { t: 400, kind: "err", data: "Program.cs(1,25): error CS1519: Invalid token\n" },
      { t: 500, kind: "exit", code: 1 },
    ];
    const { rerender } = render(
      <DebugStrip {...base({ status: "starting", buildOutput: built })} />,
    );
    expect(screen.getByTestId("debug-build")).toBeTruthy();
    expect(screen.getByTestId("watch-terminal")).toBeTruthy();

    // The failing case is the one it exists for.
    rerender(
      <DebugStrip {...base({ status: "failed", buildOutput: built, message: "build failed" })} />,
    );
    expect(screen.getByTestId("debug-build")).toBeTruthy();

    // Once the program is running, a successful build's log is a wall of
    // text between a person and the frame they are looking at.
    rerender(<DebugStrip {...base({ status: "paused", buildOutput: built })} />);
    expect(screen.queryByTestId("debug-build")).toBeNull();
  });

  it("says the build is not evidence, where the build is shown", () => {
    // The transcript is the record; the terminal is the run happening.
    // Nothing is ever verified against what a terminal showed, and the one
    // place that could be misread is beside a debugger.
    render(
      <DebugStrip
        {...base({ status: "starting", buildOutput: [{ t: 0, kind: "out", data: "ok\n" }] })}
      />,
    );
    expect(screen.getByTestId("debug-build").textContent).toContain("not a transcript");
  });

  it("shows no build chrome for a language whose generated file IS the program", () => {
    render(<DebugStrip {...base({ status: "starting", buildOutput: [] })} />);
    expect(screen.queryByTestId("debug-build")).toBeNull();
  });

  it("is nothing while idle: the Debug chip is the way in", () => {
    const { container } = render(<DebugStrip {...base({ status: "idle" })} />);
    expect(container.firstChild).toBeNull();
  });

  it("offers the stack as a combo box that selects a frame", () => {
    const onSelectFrame = vi.fn();
    render(<DebugStrip {...base({ onSelectFrame })} />);
    const select = screen.getByLabelText("Call stack") as HTMLSelectElement;
    expect([...select.options].map((option) => option.text)).toEqual([
      "line_total — line 15",
      "<module> — line 21",
    ]);
    fireEvent.change(select, { target: { value: "3" } });
    expect(onSelectFrame).toHaveBeenCalledWith(3);
  });

  it("offers Restart only for an active launch with a restart handler", () => {
    const onRestart = vi.fn();
    const { rerender } = render(<DebugStrip {...base({ onRestart })} />);
    fireEvent.click(screen.getByRole("button", { name: "Restart debugger" }));
    expect(onRestart).toHaveBeenCalledOnce();
    rerender(<DebugStrip {...base({ onRestart, status: "stopping" })} />);
    expect(screen.queryByRole("button", { name: "Restart debugger" })).toBeNull();
  });

  it("steps on F10 while paused, and never while running", () => {
    const onStep = vi.fn();
    const { rerender } = render(<DebugStrip {...base({ onStep })} />);
    fireEvent.keyDown(window, { key: "F10" });
    expect(onStep).toHaveBeenCalledWith("over");

    onStep.mockClear();
    rerender(<DebugStrip {...base({ onStep, status: "running" })} />);
    fireEvent.keyDown(window, { key: "F10" });
    expect(onStep).not.toHaveBeenCalled();
  });

  it("leaves a modified chord to the browser", () => {
    // Ctrl-F5 is a hard reload; a debugger that eats it is a debugger that
    // broke the browser.
    const onStep = vi.fn();
    render(<DebugStrip {...base({ onStep })} />);
    fireEvent.keyDown(window, { key: "F5", ctrlKey: true });
    expect(onStep).not.toHaveBeenCalled();
  });

  it("shows why a session failed, where its controls are", () => {
    // The panel's last duty, moved here with it.
    render(
      <DebugStrip
        {...base({ status: "failed", message: "no debug adapter for python on this machine." })}
      />,
    );
    expect(screen.getByRole("alert").textContent).toContain("no debug adapter");
  });

  it("installs a missing debugger and resumes without another click", async () => {
    // Protects docs/guarantees/debugging/a-missing-debugger-is-a-button.md
    //
    // The failure a person CAN fix from here. The old strip printed the whole
    // sentence — "…Install one with `hick dap install python`, or…" — and
    // truncated it at the strip's width, so the actionable half was off the
    // end of the control that could have done it.
    const onInstall = vi.fn().mockResolvedValue(undefined);
    const onStart = vi.fn();
    render(
      <DebugStrip
        {...base({
          status: "failed",
          message: "no debug adapter for python on this machine. Install one with…",
          offerInstall: { kind: "dap", language: "python" },
          onInstall,
          onStart,
        })}
      />,
    );
    expect(screen.queryByRole("button", { name: "Install it" })).toBeNull();
    await waitFor(() => expect(onInstall).toHaveBeenCalledWith({ kind: "dap", language: "python" }));
    await waitFor(() => expect(onStart).toHaveBeenCalledOnce());
  });

  it("still says the whole sentence when nothing here can install it", () => {
    render(
      <DebugStrip
        {...base({
          status: "failed",
          message: "no debug adapter for cpp on this machine. lldb-dap ships with LLVM: …",
        })}
      />,
    );
    expect(screen.getByRole("alert").textContent).toContain("lldb-dap");
  });

  it("says how a finished program ended, and offers the way back in", () => {
    // The session behind a finished strip no longer exists — the server
    // reaped it with the program — so the strip's job is the exit info, a
    // re-run, and a dismissal. Not a row of step buttons for a dead session.
    const onStart = vi.fn();
    const onStop = vi.fn();
    render(
      <DebugStrip
        {...base({ status: "finished", exitCode: 0, frames: [], selectedFrame: null, onStart, onStop })}
      />,
    );
    expect(screen.getByRole("status").textContent).toContain("finished — exit code 0");
    // Stepping verbs are gone: there is nothing they could act on.
    expect(screen.queryByLabelText("Continue")).toBeNull();
    expect(screen.queryByLabelText("Step over")).toBeNull();
    // The re-run, with the breakpoints kept locally for it.
    fireEvent.click(screen.getByLabelText("Debug again"));
    expect(onStart).toHaveBeenCalled();
    // And Stop has become a dismissal of chrome, not of a session.
    expect(screen.queryByLabelText("Stop")).toBeNull();
    fireEvent.click(screen.getByLabelText("Dismiss"));
    expect(onStop).toHaveBeenCalled();
  });

  it("shows a failing exit code, and plain 'finished' when none was reported", () => {
    const { rerender } = render(
      <DebugStrip {...base({ status: "finished", exitCode: 3, frames: [], selectedFrame: null })} />,
    );
    expect(screen.getByRole("status").textContent).toContain("finished — exit code 3");
    rerender(
      <DebugStrip {...base({ status: "finished", exitCode: null, frames: [], selectedFrame: null })} />,
    );
    expect(screen.getByRole("status").textContent).toContain("finished");
    expect(screen.getByRole("status").textContent).not.toContain("exit code");
  });

  it("lists watches and lets each be removed", () => {
    const onRemoveWatch = vi.fn();
    render(
      <DebugStrip
        {...base({ watches: [{ expression: "quantity", value: "2" }], onRemoveWatch })}
      />,
    );
    fireEvent.click(screen.getByLabelText("Stop watching quantity"));
    expect(onRemoveWatch).toHaveBeenCalledWith("quantity");
  });
});


it("shows Pause for a running session and disables it while waiting", () => {
  const onPause = vi.fn();
  const {rerender} = render(<DebugStrip {...base({status:"running", onPause})} />);
  fireEvent.click(screen.getByRole("button", {name:"Pause"}));
  expect(onPause).toHaveBeenCalledTimes(1);
  rerender(<DebugStrip {...base({status:"running", onPause, pausePending:true})} />);
  expect((screen.getByRole("button", {name:"Pausing"}) as HTMLButtonElement).disabled).toBe(true);
  rerender(<DebugStrip {...base({status:"paused", onPause})} />);
  expect(screen.queryByRole("button", {name:"Pause"})).toBeNull();
});
</storycode:copy>
<a id="f-1063c352c210-expression_statement-4"></a>
### `expression_statement`

Protects docs/guarantees/debugging/an-exception-breakpoint-uses-the-adapters-own-filters.md

<storycode:copy id="f-1063c352c210-expression_statement-4">
// Protects docs/guarantees/debugging/an-exception-breakpoint-uses-the-adapters-own-filters.md
describe("stopping on exceptions", () => {
  afterEach(cleanup);

  const caps = (filters: { id: string; label: string }[]) => ({
    conditional_breakpoints: true,
    hit_conditional_breakpoints: true,
    log_points: true,
    set_variable: true,
    restart_frame: false,
    step_in_targets: true,
    goto_targets: true,
    step_back: false,
    exception_filters: filters,
  });

  it("offers the adapter's own filters, in the adapter's own words", () => {
    render(
      <DebugStrip
        {...base({
          capabilities: caps([
            { id: "raised", label: "Raised Exceptions" },
            { id: "uncaught", label: "Uncaught Exceptions" },
          ]),
        })}
      />,
    );
    fireEvent.click(screen.getByLabelText("Debug options"));
    const switches = screen.getAllByRole("switch");
    expect(switches.map((s) => s.textContent)).toEqual([
      "Raised Exceptions",
      "Uncaught Exceptions",
    ]);
    expect(switches.every((s) => s.getAttribute("aria-checked") === "false")).toBe(true);
  });

  it("draws nothing for an adapter that has none", () => {
    render(<DebugStrip {...base({ capabilities: caps([]) })} />);
    expect(screen.queryAllByRole("switch")).toHaveLength(0);
  });

  it("shows which are on, and toggles by id", () => {
    const toggled: string[] = [];
    render(
      <DebugStrip
        {...base({
          capabilities: caps([
            { id: "raised", label: "Raised Exceptions" },
            { id: "uncaught", label: "Uncaught Exceptions" },
          ]),
          exceptionFilters: ["uncaught"],
          onToggleExceptionFilter: (id) => toggled.push(id),
        })}
      />,
    );
    fireEvent.click(screen.getByLabelText("Debug options"));
    const on = screen.getByRole("switch", { name: "Uncaught Exceptions" });
    expect(on.getAttribute("aria-checked")).toBe("true");
    fireEvent.click(screen.getByRole("switch", { name: "Raised Exceptions" }));
    // The id, never the label: the label is what a person reads and the id is
    // what the adapter answers to.
    expect(toggled).toEqual(["raised"]);
  });
});

</storycode:copy>
<a id="f-1063c352c210-expression_statement-5"></a>
### `expression_statement`

<storycode:copy id="f-1063c352c210-expression_statement-5">
describe("automatic debugger setup", () => {
  afterEach(cleanup);
  const offerInstall = { kind: "dap", language: "python" };
  it("reports installation failure and retries only when requested", async () => {
    const onInstall = vi.fn().mockRejectedValueOnce(new Error("Download failed")).mockResolvedValueOnce(undefined);
    const onStart = vi.fn();
    render(<DebugStrip {...base({ status: "failed", offerInstall, onInstall, onStart })} />);
    await waitFor(() => expect(screen.getByRole("alert").textContent).toContain("Download failed"));
    expect(onInstall).toHaveBeenCalledTimes(1);
    expect(onStart).not.toHaveBeenCalled();
    fireEvent.click(screen.getByRole("button", { name: "Retry installation" }));
    await waitFor(() => expect(onStart).toHaveBeenCalledOnce());
    expect(onInstall).toHaveBeenCalledTimes(2);
  });
  it("does not start a session after setup is dismissed", async () => {
    let finish!: () => void;
    const pending = new Promise<void>(resolve => { finish = resolve; });
    const onInstall = vi.fn(() => pending);
    const onStart = vi.fn();
    const { rerender } = render(<DebugStrip {...base({ status: "failed", offerInstall, onInstall, onStart })} />);
    await waitFor(() => expect(onInstall).toHaveBeenCalledOnce());
    rerender(<DebugStrip {...base({ status: "idle", onStart })} />);
    finish();
    await pending;
    expect(onStart).not.toHaveBeenCalled();
  });
  it("does not loop installations if starting still reports a missing adapter", async () => {
    const onInstall = vi.fn().mockResolvedValue(undefined);
    const onStart = vi.fn();
    const { rerender } = render(<DebugStrip {...base({ status: "failed", offerInstall, onInstall, onStart })} />);
    await waitFor(() => expect(onStart).toHaveBeenCalledOnce());
    rerender(<DebugStrip {...base({ status: "starting", onInstall, onStart })} />);
    rerender(<DebugStrip {...base({ status: "failed", offerInstall, onInstall, onStart })} />);
    await waitFor(() => expect(screen.getByRole("alert").textContent).toContain("still unavailable"));
    expect(onInstall).toHaveBeenCalledOnce();
  });
});

</storycode:copy>
<a id="f-1063c352c210-expression_statement-6"></a>
### `expression_statement`

<storycode:copy id="f-1063c352c210-expression_statement-6">
// Guarantee: docs/guarantees/agent/ui-action-dispatch.md
it("shares actual installer retry and refuses to restart a replacement target after a late installation", async () => {
  const registry = new UiActions({ workspace: "p", window: "w" }, () => true, async () => {});
  let release!: () => void;
  const install = vi.fn().mockRejectedValueOnce(Error("first download failed")).mockImplementationOnce(() => new Promise<void>(resolve => { release = resolve; }));
  const start = vi.fn();
  const ui = (program: string) => <UiActionContext.Provider value={registry}><DebugStrip {...base({ program, status: "failed", offerInstall: { kind: "dap", language: "python" }, onInstall: install, onStart: start })} /></UiActionContext.Provider>;
  const rendered = render(ui("first.py"));
  const action = () => registry.groups().groups.flatMap(group => registry.observe(group).actions).find(action => action.label === "Retry python debugger installation")!;
  try {
    await waitFor(() => expect(screen.getByRole("alert").textContent).toContain("first download failed"));
    const descriptor = action(); let pending!: ReturnType<typeof registry.act>;
    await act(async () => { pending = registry.act(registry.scope, { id: "agent", kind: "agent" }, { handle: descriptor.handle, arguments: {}, request_id: "retry" }); });
    expect(install).toHaveBeenCalledTimes(2); expect(start).not.toHaveBeenCalled();
    rendered.rerender(ui("second.py"));
    await act(async () => { release(); expect(await pending).toMatchObject({ outcome: { status: "unavailable", reason: expect.stringContaining("source/setup owner") } }); });
    expect(start).not.toHaveBeenCalled();
    expect(screen.getByRole("alert").textContent).toContain("no debugger restart was requested");
    expect(await registry.act(registry.scope, { id: "agent", kind: "agent" }, { handle: descriptor.handle, arguments: {}, request_id: "old-target" })).toMatchObject({ status: "unavailable" });
    install.mockResolvedValue(undefined);
    await act(async () => expect(await registry.act(registry.scope, { id: "agent", kind: "agent" }, { handle: action().handle, arguments: {}, request_id: "current-target" })).toMatchObject({ outcome: { value: { installation_completed: true, debugger_restart_requested: true, running_debuggee: "not established" } } }));
    expect(start).toHaveBeenCalledTimes(1);
  } finally { rendered.unmount(); }
});

</storycode:copy>
<a id="f-1063c352c210-expression_statement-7"></a>
### `expression_statement`

The cursor test moves the editor selection after opening the options and checks that execution uses the new line. Changing the source proof or leaving the stopped state removes permission to send that line.

<storycode:copy id="f-1063c352c210-expression_statement-7">
// Guarantee: docs/guarantees/agent/ui-action-dispatch.md
it("cancels the originating setup request without claiming to undo a shared download", async () => {
  const registry = new UiActions({ workspace: "p", window: "w" }, () => true, async () => {});
  let release!: () => void;
  const install = vi.fn().mockRejectedValueOnce(Error("download failed")).mockImplementationOnce(() => new Promise<void>(resolve => { release = resolve; }));
  const start = vi.fn();
  const rendered = render(<UiActionContext.Provider value={registry}><DebugStrip {...base({ status: "failed", offerInstall: { kind: "dap", language: "python" }, onInstall: install, onStart: start })} /></UiActionContext.Provider>);
  try {
    await waitFor(() => expect(screen.getByRole("alert").textContent).toContain("download failed"));
    const descriptor = registry.groups().groups.flatMap(group => registry.observe(group).actions).find(action => action.label === "Retry python debugger installation")!;
    const actor = { id: "agent", kind: "agent" as const }; let pending!: ReturnType<typeof registry.act>;
    await act(async () => { pending = registry.act(registry.scope, actor, { handle: descriptor.handle, arguments: {}, request_id: "cancel-setup" }); });
    expect(registry.cancel(registry.scope, actor, "cancel-setup")).toBe(true);
    await act(async () => { release(); expect(await pending).toMatchObject({ outcome: { status: "unavailable", reason: expect.stringContaining("no debugger restart") } }); });
    expect(start).not.toHaveBeenCalled(); expect(install).toHaveBeenCalledTimes(2);
    expect(screen.getByRole("alert").textContent).toContain("Installation may have completed");
  } finally { rendered.unmount(); }
});

it("reads complete selected-frame locals only while current, distinguishing pending, refused and empty",()=>{
 const variables=[{name:"not_in_source",value:"41",type_name:"int",variables_reference:0}];const rendered=render(<DebugStrip {...base({variables})}/>);
 const locals=()=>screen.queryByRole("region",{name:"Selected-frame locals"});expect(locals()?.textContent).toContain("not_in_source = 41 · int");
 rendered.rerender(<DebugStrip {...base({variables,frameVariablesPending:true})}/>);expect(locals()).toBeNull();
 rendered.rerender(<DebugStrip {...base({variables,frameVariablesMessage:"provider refused"})}/>);expect(locals()).toBeNull();expect(screen.getByText("Frame locals unavailable: provider refused")).toBeTruthy();
 rendered.rerender(<DebugStrip {...base({variables:[]})}/>);expect(locals()?.textContent).toContain("No variables reported");
 rendered.rerender(<DebugStrip {...base({variables,status:"running"})}/>);expect(locals()).toBeNull();
});
it('retains test process identity without program restart or automatic tool setup',()=>{const start=vi.fn(),release=vi.fn();const rendered=render(<DebugStrip {...base({status:'failed',message:'Provider unavailable',onStart:start,offerInstall:{kind:'debugger',language:'python'},sourceTestIntent:{choice:{candidateName:'TestChoice.test_selected',selection:{kind:'name_filter'}}} as never,releaseSourceTest:release})}/>);try{fireEvent.click(rendered.container.querySelector('[aria-label="Debug options"]')!);expect(screen.queryByRole('button',{name:'Debug again'})).toBeNull();expect(screen.queryByText(/Install.*debugger/)).toBeNull();expect(rendered.container.querySelector('[aria-label="Test debug process"]')?.textContent).toContain('Collected test verdicts are unavailable');fireEvent.click(screen.getByRole('button',{name:'Release retained test selection'}));expect(release).toHaveBeenCalledOnce();expect(start).not.toHaveBeenCalled();}finally{rendered.unmount();}});
it("inserts an adapter suggestion into the draft without evaluating", async () => {
  const query = vi.fn(async () => "value");
  const completeExpression = vi.fn(async () => [
    { label: "Length", text: "Length", start: 4, length: 3, selection_start: 6, selection_length: 0 },
  ]);
  const rendered = render(<DebugStrip {...base({ query, completeExpression })} />);
  try {
    fireEvent.click(screen.getByLabelText("Debug options"));
    fireEvent.click(screen.getByText("Evaluate expression"));
    const field = screen.getByLabelText<HTMLInputElement>("Expression");
    fireEvent.change(field, { target: { value: "row.Len" } });
    field.setSelectionRange(7, 7);
    await act(async () => { fireEvent.click(screen.getByRole("button", { name: "Suggest" })); });
    expect(completeExpression).toHaveBeenCalledWith("row.Len", 7);
    fireEvent.click(screen.getByRole("button", { name: "Length" }));
    expect(field.value).toBe("row.Length");
    expect(query).not.toHaveBeenCalled();
  } finally { rendered.unmount(); }
});
it("evaluates only on submit and retires results on a frame change", async () => {
  let resolve!: (value: string | null) => void;
  const query = vi.fn(() => new Promise<string | null>(done => { resolve = done; }));
  const props = base({ query, threadStop: 1, selectedThread: 7,
    variables: [{ name: "quantity", value: "3", variables_reference: 0 }] });
  const rendered = render(<DebugStrip {...props} />);
  fireEvent.click(screen.getByLabelText("Debug options"));
  fireEvent.click(screen.getByText("Evaluate expression"));
  const field = screen.getByLabelText("Expression");
  const list = document.getElementById(field.getAttribute("list")!);
  expect(list?.querySelector("option")?.value).toBe("quantity");
  fireEvent.change(field, { target: { value: "quantity * 2" } });
  expect(query).not.toHaveBeenCalled();
  fireEvent.click(screen.getByRole("button", { name: "Evaluate" }));
  expect(query).toHaveBeenCalledWith("quantity * 2");
  await act(async () => resolve("6"));
  expect(screen.getByRole("status", { name: "Evaluation result" }).textContent).toContain("quantity * 2 · 6");
  fireEvent.click(screen.getByRole("button", { name: "Evaluate" }));
  rendered.rerender(<DebugStrip {...props} selectedFrame={9} />);
  await act(async () => resolve("old frame value"));
  expect(screen.queryByText("old frame value")).toBeNull();
});
it('keeps automatic launch inventory notices readable in the existing floating options',()=>{const rendered=render(<DebugStrip {...base({launchNotices:['Unreadable source remains unsupported.']})}/>);try{const options=rendered.container.querySelector('[aria-label="Debug options"]')!;fireEvent.click(options);expect(rendered.container.querySelector('[aria-label="Launch source notices"]')?.textContent).toContain('Unreadable source remains unsupported.');}finally{rendered.unmount();}});
it("runs to the current editor cursor from a source-bound stop", async () => {
  const { EditorView } = await import("@codemirror/view");
  const wrapper = document.body.appendChild(document.createElement("div"));
  const host = wrapper.appendChild(document.createElement("div"));
  host.className = "editor-cm-host";
  wrapper.appendChild(document.createElement("div")).className = "cm-debug-rail";
  const view = new EditorView({ doc: "first\nsecond\nthird\n", parent: host });
  const onRunTo = vi.fn();
  const props = base({
    editorView: view,
    onRunTo,
    positionSourceBound: true,
    selectedFrame: 1,
    frames: [{ id: 1, name: "main", in_document: true, line: 0, source: "main.cs" }],
    capabilities: {
      run_to: true, force_run_to: true, conditional_breakpoints: false, hit_conditional_breakpoints: false,
      log_points: false, set_variable: false, restart_frame: false, step_in_targets: false,
      goto_targets: false, step_back: false, exception_filters: [],
    },
  });
  const rendered = render(<DebugStrip {...props} />);
  try {
    await act(async () => { fireEvent.click(screen.getByLabelText("Debug options")); });
    view.dispatch({ selection: { anchor: view.state.doc.line(3).from } });
    const cursor = () => screen.getByRole("button", { name: "Run to cursor" }) as HTMLButtonElement;
    fireEvent.click(cursor());
    expect(onRunTo).toHaveBeenCalledExactlyOnceWith(2);
    fireEvent.click(screen.getByRole("button", { name: "Force run to cursor" }));
    expect(onRunTo).toHaveBeenLastCalledWith(2, true);
    rendered.rerender(<DebugStrip {...props} positionSourceBound={false} />);
    expect(cursor().disabled).toBe(true);
    fireEvent.click(cursor());
    expect(onRunTo).toHaveBeenCalledTimes(2);
    rendered.rerender(<DebugStrip {...props} status="running" />);
    expect(screen.queryByRole("button", { name: "Run to cursor" })).toBeNull();
  } finally {
    rendered.unmount();
    view.destroy();
    wrapper.remove();
  }
});
</storycode:copy>

### Assemble `apps/web/src/debug/DebugStrip.test.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/debug/DebugStrip.test.tsx"><storycode:paste select="#f-1063c352c210-expression_statement"/><storycode:paste select="#f-1063c352c210-expression_statement-2"/><storycode:paste select="#f-1063c352c210-base"/><storycode:paste select="#f-1063c352c210-expression_statement-3"/><storycode:paste select="#f-1063c352c210-expression_statement-4"/><storycode:paste select="#f-1063c352c210-expression_statement-5"/><storycode:paste select="#f-1063c352c210-expression_statement-6"/><storycode:paste select="#f-1063c352c210-expression_statement-7"/></storycode:file>


</storycode:doc>
